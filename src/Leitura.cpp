#include <Arduino.h>

const int pinoEntrada = 8;    // PCINT0
const int pinoSaida   = 10;   // OC1B (Timer1)

const uint8_t N_MEDIA = 8;           // amostras na média móvel
const float   HISTERESE = 0.75;      // só atualiza se a diferença passar disso (em níveis)
const unsigned long TIMEOUT_US = 50000;

volatile unsigned long tUltimaQueda = 0;
volatile unsigned long tBaixo = 0;
volatile unsigned long tPeriodo = 0;
volatile unsigned long tUltimaBorda = 0;
volatile bool novaMedida = false;

float amostras[N_MEDIA];
uint8_t idx = 0;
bool bufferCheio = false;
int pwmAtual = -1;

// Entrada ativa em LOW: duty = tempo em LOW / período
ISR(PCINT0_vect) {
  unsigned long agora = micros();
  tUltimaBorda = agora;
  if (PINB & _BV(PB0)) {                    // subida: fim do pulso LOW
    tBaixo = agora - tUltimaQueda;
    novaMedida = true;
  } else {                                  // descida: início do pulso LOW
    tPeriodo = agora - tUltimaQueda;
    tUltimaQueda = agora;
  }
}

void setupPWMRapido() {
  pinMode(pinoSaida, OUTPUT);
  TCCR1A = _BV(WGM10);                      // Fast PWM 8 bits (OC1B desconectado por padrão)
  TCCR1B = _BV(WGM12) | _BV(CS10);          // prescaler 1 -> 62,5 kHz
  OCR1B = 0;
}

void escreverPWM(uint8_t v) {
  if (v == 0) {
    TCCR1A &= ~_BV(COM1B1);
    digitalWrite(pinoSaida, LOW);
  } else if (v == 255) {
    TCCR1A &= ~_BV(COM1B1);
    digitalWrite(pinoSaida, HIGH);
  } else {
    OCR1B = v;
    TCCR1A |= _BV(COM1B1);
  }
}

void setup() {
  Serial.begin(9600);
  pinMode(pinoEntrada, INPUT);
  setupPWMRapido();

  PCICR  |= _BV(PCIE0);                     // habilita pin change no grupo PCINT[7:0]
  PCMSK0 |= _BV(PCINT0);                     // pino 8

  Serial.println("=== MONITORAMENTO PWM ===");
  Serial.println("-----------------------------------");
}

void loop() {
  static unsigned long ultimoPrint = 0;

  // Copia atômica das medidas (variáveis de 32 bits precisam de proteção)
  noInterrupts();
  unsigned long baixo = tBaixo;
  unsigned long periodo = tPeriodo;
  unsigned long ultimaBorda = tUltimaBorda;
  bool nova = novaMedida;
  novaMedida = false;
  interrupts();

  bool semSinal = (micros() - ultimaBorda) > TIMEOUT_US;
  float duty = 0.0;                          // 0.0 a 255.0
  bool atualizar = false;

  if (semSinal) {
    // Sem bordas: nível fixo na entrada
    duty = (digitalRead(pinoEntrada) == LOW) ? 255.0 : 0.0;
    for (uint8_t i = 0; i < N_MEDIA; i++) {
      amostras[i] = duty;
    }
    bufferCheio = true;
    idx = 0;
    atualizar = true;
  } else if (nova && periodo > 0 && baixo <= periodo) {
    amostras[idx] = 255.0 * (float)baixo / (float)periodo;
    idx = (idx + 1) % N_MEDIA;
    if (idx == 0) bufferCheio = true;

    uint8_t n = bufferCheio ? N_MEDIA : idx;
    float soma = 0;
    for (uint8_t i = 0; i < n; i++) {
      soma += amostras[i];
    }
    duty = soma / (float)n;
    atualizar = true;
  }

  if (atualizar) {
    if (semSinal) {
      int v = (int)duty;
      if (v != pwmAtual) { 
        escreverPWM(v); 
        pwmAtual = v; 
      }
    } else {
      int novo = constrain((int)round(duty), 0, 255);
      // Histerese: ignora tremida perto da fronteira entre níveis
      if (pwmAtual < 0 || fabs(duty - (float)pwmAtual) > HISTERESE) {
        escreverPWM(novo);
        pwmAtual = novo;
      }
    }
  }

  // Serial a cada 250 ms
  if (millis() - ultimoPrint >= 250) {
    ultimoPrint = millis();
    float porcentagem = (pwmAtual < 0 ? 0 : pwmAtual) * 100.0 / 255.0;
    float tensao = (pwmAtual < 0 ? 0 : pwmAtual) * 10.0 / 255.0;
    Serial.print("PWM lido: ");
    Serial.print(pwmAtual < 0 ? 0 : pwmAtual);
    Serial.print(" | Duty Cycle: ");
    Serial.print(porcentagem, 1);
    Serial.print("% | Vout esperada: ");
    Serial.print(tensao, 2);
    Serial.println(" V");
  }
}