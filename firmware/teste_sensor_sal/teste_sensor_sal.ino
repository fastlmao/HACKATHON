/*
 * Fiel Amigo — teste do sensor de sal real (ESP32 + ADS1115)
 * Segue o mapa do README (elétrodo comum, issue #1).
 *
 *   GPIO25 ---- 1 kΩ ----+---- parafuso SAL ~~~ água ~~~ parafuso COMUM (o mais baixo) ---- GPIO26
 *                        |
 *                    ADS1115 A0
 *
 * vA: GPIO25 = 3,3 V, GPIO26 = 0 V  -> vA = 3,3·Rw/(R+Rw)
 * vB: GPIO25 = 0 V,   GPIO26 = 3,3 V -> vB = 3,3·R/(R+Rw)
 * vA/vB = Rw/R (não depende do valor exato dos 3,3 V). Seco: vB ≈ 0.
 * Mesmo tempo em cada polaridade; entre leituras todos os GPIO em INPUT.
 * Os GPIO dos níveis (4 e 13) ficam sempre em INPUT neste teste.
 *
 * ADS1115 (KY-053): VDD->3V3, GND->GND, SCL->GPIO22, SDA->GPIO21, ADDR->GND (0x48).
 * Biblioteca: "Adafruit ADS1X15" (Gestor de Bibliotecas do Arduino IDE).
 */
#include <Wire.h>
#include <Adafruit_ADS1X15.h>

const int   PIN_SAL     = 25;
const int   PIN_COMUM   = 26;
const int   PIN_CHEIO   = 4;        // não usado aqui, fica em INPUT
const int   PIN_VAZIO   = 13;       // não usado aqui, fica em INPUT
const float R_SERIE     = 1000.0;   // ohm. Medir com o multímetro e pôr o valor real
const float VB_MIN      = 0.005;    // V. Abaixo disto: sensor seco (evita dividir por 0)
const int   N_MEDIAS    = 8;        // pares vA/vB por amostra
const unsigned long PERIODO_MS = 1000;

Adafruit_ADS1115 ads;

float lerA0() {
  return ads.computeVolts(ads.readADC_SingleEnded(0));
}

void todosEmInput() {
  pinMode(PIN_SAL, INPUT);   pinMode(PIN_COMUM, INPUT);
  pinMode(PIN_CHEIO, INPUT); pinMode(PIN_VAZIO, INPUT);
}

// Mede vA e vB médios (V). Devolve true se o sensor estiver molhado.
bool medirSal(float &vA, float &vB) {
  vA = 0; vB = 0;
  pinMode(PIN_SAL, OUTPUT);
  pinMode(PIN_COMUM, OUTPUT);
  for (int i = 0; i < N_MEDIAS; i++) {
    digitalWrite(PIN_SAL, HIGH); digitalWrite(PIN_COMUM, LOW);   // polaridade A
    delayMicroseconds(200);
    vA += lerA0();
    digitalWrite(PIN_SAL, LOW);  digitalWrite(PIN_COMUM, HIGH);  // polaridade B
    delayMicroseconds(200);
    vB += lerA0();
  }
  digitalWrite(PIN_COMUM, LOW);
  todosEmInput();
  vA /= N_MEDIAS; vB /= N_MEDIAS;
  return vB > VB_MIN;
}

void setup() {
  Serial.begin(115200);
  delay(500);
  todosEmInput();
  Wire.begin(21, 22);
  if (!ads.begin(0x48)) {
    Serial.println("ERRO: ADS1115 não encontrado. Verifica SDA=21, SCL=22, VDD=3V3, ADDR=GND.");
    while (true) delay(1000);
  }
  ads.setGain(GAIN_ONE);                 // ±4,096 V (entradas nunca acima de 3,3 V)
  ads.setDataRate(RATE_ADS1115_860SPS);  // leitura rápida (~1,2 ms)
  Serial.println("vA(V)  vB(V)  vA/vB  R_agua(ohm)  G(mS)");
}

void loop() {
  static unsigned long t0 = 0;
  if (millis() - t0 < PERIODO_MS) return;
  t0 = millis();

  float vA, vB;
  if (!medirSal(vA, vB)) {
    Serial.printf("%.3f  %.3f  seco (elétrodos fora de água?)\n", vA, vB);
    return;
  }
  float razao = vA / vB;            // = Rw/R -> é este número que vai para a calibração
  float rAgua = razao * R_SERIE;
  float g_mS  = 1000.0 / rAgua;
  Serial.printf("%.3f  %.3f  %8.3f  %9.0f  %7.3f\n", vA, vB, razao, rAgua, g_mS);
}
