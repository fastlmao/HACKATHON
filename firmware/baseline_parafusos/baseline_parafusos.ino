/*
 * Fiel Amigo — baseline da sonda de PARAFUSOS M8 (só medição, sem conversão para g/L).
 * Imprime o valor bruto K = vB/vA, que mais tarde vai para a tabela CAL_K do fiel_amigo.
 * 1 leitura a cada 10 s, com corrente SÓ durante a leitura (~10 ms) para não polarizar.
 *
 * Ligações (iguais às de antes, só trocam as pontas pelos parafusos):
 *   GPIO25 -> R1 1 kΩ -> nó (ADS1115 A0 + parafuso SAL, fio verde) ~ água ~ parafuso COMUM (fio branco) -> GPIO26
 *   ADS1115: VDD 3V3, GND, SCL 22, SDA 21, ADDR GND.
 *
 * Ler no portátil (Serial Monitor do IDE não funciona):
 *   stty -F /dev/ttyUSB0 115200 raw -echo; cat /dev/ttyUSB0
 *
 * Colunas: n, t(s), vA(V), vB(V), K=vB/vA, R_agua(Ω)=R1/K, média de K no último minuto (6 leituras), estado.
 */
#include <Wire.h>
#include <Adafruit_ADS1X15.h>

const int   PIN_SAL    = 25;
const int   PIN_COMUM  = 26;
const float R1         = 979.0;   // Ω, medido com o multímetro
const float VB_MIN     = 0.005;   // V. Abaixo disto: parafusos fora de água
const int   N_PARES    = 8;       // pares A/B por leitura
const unsigned long PERIODO_MS = 10000;  // 10 s entre leituras
const int   N_JANELA   = 6;       // média de 1 minuto
const float ESTAVEL_PC = 3.0;     // % — janela cheia e (máx-mín)/média abaixo disto = "estável"

Adafruit_ADS1115 ads;
float janela[N_JANELA]; int nJ = 0, iJ = 0;
unsigned long n = 0, ultimo = 0;

float lerA0() { return ads.computeVolts(ads.readADC_SingleEnded(0)); }

// Uma leitura: liga os pinos, alterna a polaridade (A então B), desliga tudo.
void medir(float &vA, float &vB) {
  vA = 0; vB = 0;
  pinMode(PIN_SAL, OUTPUT); pinMode(PIN_COMUM, OUTPUT);
  for (int i = 0; i < N_PARES; i++) {
    digitalWrite(PIN_SAL, HIGH); digitalWrite(PIN_COMUM, LOW);  delayMicroseconds(200); vA += lerA0();
    digitalWrite(PIN_SAL, LOW);  digitalWrite(PIN_COMUM, HIGH); delayMicroseconds(200); vB += lerA0();
  }
  digitalWrite(PIN_COMUM, LOW);
  pinMode(PIN_SAL, INPUT); pinMode(PIN_COMUM, INPUT);   // sem corrente até à próxima leitura
  vA /= N_PARES; vB /= N_PARES;
}

void cabecalho() {
  Serial.println("n    t(s)   vA(V)   vB(V)   K        R_agua(ohm) | K_med_1min  estado");
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.println("=== Fiel Amigo: baseline parafusos M8 (1 leitura / 10 s) ===");
  Wire.begin(21, 22);
  if (!ads.begin(0x48)) { Serial.println("ERRO: ADS1115 não encontrado (SDA 21, SCL 22, VDD 3V3, ADDR GND)."); while (true) delay(1000); }
  ads.setGain(GAIN_ONE);                 // ±4,096 V
  ads.setDataRate(RATE_ADS1115_860SPS);
  pinMode(PIN_SAL, INPUT); pinMode(PIN_COMUM, INPUT);
  Serial.println("ADS1115 OK. Primeira leitura já a seguir.");
  cabecalho();
  ultimo = millis() - PERIODO_MS;        // mede logo
}

void loop() {
  if (millis() - ultimo < PERIODO_MS) return;
  ultimo = millis();
  n++;
  if (n % 30 == 0) cabecalho();          // repete o cabeçalho a cada 5 min

  float vA, vB;
  medir(vA, vB);
  float t = millis() / 1000.0;

  if (vB < VB_MIN) {
    Serial.printf("%-4lu %-6.0f %.4f  %.4f  seco (parafusos fora de água?)\n", n, t, vA, vB);
    nJ = 0; iJ = 0;                      // recomeça a média na próxima taça
    return;
  }

  float k = vB / vA;
  janela[iJ] = k; iJ = (iJ + 1) % N_JANELA; if (nJ < N_JANELA) nJ++;
  float m = 0, mn = 1e9, mx = -1e9;
  for (int i = 0; i < nJ; i++) { m += janela[i]; mn = min(mn, janela[i]); mx = max(mx, janela[i]); }
  m /= nJ;
  float spread = (mx - mn) / m * 100.0;

  const char *estado;
  if (nJ < N_JANELA)             estado = "(a estabilizar)";
  else if (spread < ESTAVEL_PC)  estado = "ESTAVEL";
  else                           estado = "(a variar)";

  Serial.printf("%-4lu %-6.0f %.4f  %.4f  %.5f  %-11.0f | %.5f     %s\n",
                n, t, vA, vB, k, R1 / k, m, estado);
}
