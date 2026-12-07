#include <Arduino.h>

const uint8_t  PINO_PWM   = 9;          // PB1 / OC1A (Timer1)
const uint8_t  PINO_BOTAO = 2;          // Botão entre o pino 2 e GND
const uint16_t TOPO       = 3999;       // ~500 Hz com prescaler 8
const uint8_t  PASSO_PCT  = 10;
const uint16_t DEBOUNCE_MS = 50;

uint8_t  porcentagem   = 10;            // começa em 10%
bool     botaoAnterior = HIGH;          // HIGH = solto (INPUT_PULLUP)
uint32_t tBotao        = 0;

void aplicaPWM() {
  if (porcentagem >= 100) {
    TCCR1A &= ~_BV(COM1A1);             // desconecta o timer do pino
    PORTB  |=  _BV(PB1);                // HIGH fixo
  } else if (porcentagem == 0) {
    TCCR1A &= ~_BV(COM1A1);
    PORTB  &= ~_BV(PB1);                // LOW fixo
  } else {
    OCR1A = (uint32_t)porcentagem * TOPO / 100;
    TCCR1A |= _BV(COM1A1);              // conecta o timer ao pino
  }

  Serial.print(F("PWM: "));
  Serial.print(porcentagem);
  Serial.println('%');
}

void setup() {
  pinMode(PINO_PWM, OUTPUT);
  pinMode(PINO_BOTAO, INPUT_PULLUP);
  Serial.begin(9600);

  // Timer1: Fast PWM modo 14 (TOPO em ICR1), prescaler 8
  TCCR1A = _BV(WGM11);                  // COM1A1 é ligado só em 1-99%
  TCCR1B = _BV(WGM13) | _BV(WGM12) | _BV(CS11);
  ICR1   = TOPO;
  OCR1A  = 0;

  aplicaPWM();                          // aplica os 10% iniciais
}

void loop() {
  bool botaoAtual = digitalRead(PINO_BOTAO);

  if (botaoAtual == LOW && botaoAnterior == HIGH &&
      (millis() - tBotao) > DEBOUNCE_MS) {
    tBotao = millis();

    porcentagem += PASSO_PCT;
    if (porcentagem > 100) porcentagem = 0;   // depois do 100% volta para 0%

    aplicaPWM();
  }

  botaoAnterior = botaoAtual;
}