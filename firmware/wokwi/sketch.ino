/*
 * Fiel Amigo — demolhador automático de bacalhau (equipa Sal Q.B.)
 * Firmware de SIMULAÇÃO para o Wokwi (Fase 0).
 *
 * O que está simulado:
 *   - Pot "SAL"  (GPIO34) faz de sensor de sal.   No real: ADS1115 canal A0.
 *   - Pot "TEMP" (GPIO35) faz de NTC (0–15 °C).    No real: ADS1115 canal A3.
 *   - Sensores de nível "cheio"/"vazio": simulados por tempo. No real: ADS1115 A1/A2.
 *
 * Tempo acelerado: cada amostra (1 s real) conta como 1 minuto de demolha.
 *   8 h de troca forçada = 8 min reais.
 *
 * Ciclo: ENCHER -> DEMOLHAR -> (água saturada) -> ESVAZIAR -> ENCHER ...
 *        quando o patamar de sal de um ciclo fica abaixo do ALVO -> PRONTO.
 */

#include <ESP32Servo.h>
#include <TM1637Display.h>
#include <math.h>

// ============ PINOS (briefing, secção 6) ============
const int PIN_SAL        = 34;  // ADC1 (simulação)
const int PIN_TEMP       = 35;  // ADC1 (simulação)
const int PIN_SERVO_ENCH = 18;  // servo da válvula de cima (encher)
const int PIN_SERVO_ESVZ = 19;  // servo da válvula de baixo (esvaziar)
const int PIN_TM_CLK     = 16;
const int PIN_TM_DIO     = 17;
const int PIN_BUZZER     = 23;  // no real: via transístor PN2222
const int PIN_LED_VERDE  = 27;
const int PIN_LED_VERM   = 14;

// ============ PARÂMETROS (afinar aqui) ============
const unsigned long AMOSTRA_MS = 1000;  // 1 s real = 1 min simulado

const float SAL_MAX_GL     = 10.0;  // pot no máximo = 10 g/L
const float ALVO_GL        = 1.0;   // patamar abaixo disto = bacalhau pronto
const float LIMIAR_DCDT    = 0.02;  // g/L por minuto: abaixo disto a água "parou" de salgar
const int   JANELA_MIN     = 5;     // dC/dt calculado sobre os últimos 5 min
const int   ESTAVEL_N      = 3;     // nº de amostras seguidas abaixo do limiar para trocar
const int   DEMOLHA_MIN    = 20;    // tempo mínimo de demolha por ciclo (min)
const int   DEMOLHA_MAX    = 480;   // troca forçada ao fim de 8 h (min)
const float TEMP_ALARME_C  = 7.0;   // acima disto: alarme (DECO: 0–7 °C)

// Níveis simulados (no real lê-se o sensor; o TIMEOUT fica igual)
const int TEMPO_ENCHER_MIN   = 3;
const int TEMPO_ESVAZIAR_MIN = 3;
const int TIMEOUT_VALVULA    = 10;  // se não encher/esvaziar em 10 min -> ERRO

// Ângulos das válvulas: CONFIRMAR com o cupão impresso
const int ANG_ABERTO  = 0;
const int ANG_FECHADO = 90;

// ============ ESTADO ============
enum Estado { ENCHER, DEMOLHAR, ESVAZIAR, PRONTO, ERRO };
const char* NOME_ESTADO[] = { "ENCHER", "DEMOLHAR", "ESVAZIAR", "PRONTO", "ERRO" };
Estado estado = ENCHER;

Servo servoEncher, servoEsvaziar;
TM1637Display ecra(PIN_TM_CLK, PIN_TM_DIO);

unsigned long ultimaAmostra = 0;
int   minutosEstado = 0;        // minutos desde que entrou no estado atual
int   minutosTotal  = 0;        // minutos desde o arranque
int   ciclo         = 1;
float hist[JANELA_MIN + 1];     // histórico circular de leituras de sal
int   nHist = 0;
int   contEstavel = 0;
float dcdt = 0;

const int MAX_CICLOS = 20;
float patamares[MAX_CICLOS];
int   inicioCiclo = 0;          // minutosTotal no início do ciclo atual
float duracaoMediaCiclo = 0;
int   previsaoMin = -1;         // -1 = sem previsão ainda

// ============ SENSORES ============
// Sal em g/L. Na versão real: ler ADS1115 A0 com excitação alternada e aplicar
// a curva de calibração (0/1/2/5/10 g/L).
float lerSal() {
  long soma = 0;
  for (int i = 0; i < 16; i++) soma += analogRead(PIN_SAL);  // média de 16
  return (soma / 16.0) / 4095.0 * SAL_MAX_GL;
}

// Temperatura em °C. Na versão real: NTC 10K no ADS1115 A3 (equação Beta).
float lerTemperatura() {
  return analogRead(PIN_TEMP) / 4095.0 * 15.0;
}

// Compensação para 20 °C (~2 %/°C). Desligada na simulação porque o pot
// já representa g/L "verdadeiros". Ligar no hardware real.
const bool COMPENSAR_TEMP = false;
float compensar(float c, float t) {
  return COMPENSAR_TEMP ? c / (1.0 + 0.02 * (t - 20.0)) : c;
}

bool nivelCheio() { return minutosEstado >= TEMPO_ENCHER_MIN; }   // real: ADS1115 A1
bool nivelVazio() { return minutosEstado >= TEMPO_ESVAZIAR_MIN; } // real: ADS1115 A2

// ============ ATUADORES ============
void valvulas(bool encher, bool esvaziar) {
  servoEncher.write(encher ? ANG_ABERTO : ANG_FECHADO);
  servoEsvaziar.write(esvaziar ? ANG_ABERTO : ANG_FECHADO);
}

void buzzer(bool ligado) {
  // Wokwi tem buzzer passivo -> tone(). O real (TMB12A05) é ativo -> digitalWrite.
  if (ligado) tone(PIN_BUZZER, 2000, 150); else noTone(PIN_BUZZER);
}

// ============ ECRÃ TM1637 ============
// Segmentos: A=0x01 B=0x02 C=0x04 D=0x08 E=0x10 F=0x20 G=0x40, ponto=0x80
const uint8_t TXT_ENCH[] = { 0x79, 0x54, 0x39, 0x76 };  // "EnCH"
const uint8_t TXT_ESVA[] = { 0x79, 0x6D, 0x3E, 0x77 };  // "ESUA"
const uint8_t TXT_PRON[] = { 0x73, 0x50, 0x5C, 0x54 };  // "Pron"
const uint8_t TXT_ERRO[] = { 0x79, 0x50, 0x50, 0x5C };  // "Erro"

void mostrarGL(float g) {               // ex.: " 2.4 "
  int v = constrain((int)lroundf(g * 10), 0, 999);
  uint8_t s[4];
  s[0] = (v >= 100) ? ecra.encodeDigit(v / 100) : 0;
  s[1] = ecra.encodeDigit((v / 10) % 10) | 0x80;
  s[2] = ecra.encodeDigit(v % 10);
  s[3] = 0;
  ecra.setSegments(s);
}

void mostrarHoras(int h) {              // ex.: "  9h"
  h = constrain(h, 0, 999);
  uint8_t s[4] = { 0, 0, 0, 0x74 };     // 0x74 = "h"
  s[2] = ecra.encodeDigit(h % 10);
  if (h >= 10)  s[1] = ecra.encodeDigit((h / 10) % 10);
  if (h >= 100) s[0] = ecra.encodeDigit(h / 100);
  ecra.setSegments(s);
}

// ============ LÓGICA ============
void mudarEstado(Estado novo) {
  estado = novo;
  minutosEstado = 0;
  Serial.printf(">> [%4d min] Estado: %s\n", minutosTotal, NOME_ESTADO[novo]);
}

// Atualiza o histórico e devolve dC/dt (g/L por min) sobre a janela.
float atualizarDcdt(float c) {
  for (int i = JANELA_MIN; i > 0; i--) hist[i] = hist[i - 1];
  hist[0] = c;
  if (nHist < JANELA_MIN + 1) nHist++;
  if (nHist < JANELA_MIN + 1) return 999;  // ainda sem dados suficientes
  return (hist[0] - hist[JANELA_MIN]) / JANELA_MIN;
}

// Previsão geométrica: patamares P(n) ≈ P(n-1)·r
void atualizarPrevisao(int n) {
  previsaoMin = -1;
  if (n < 2) return;
  float r = patamares[n - 1] / patamares[n - 2];
  if (r <= 0 || r >= 0.95) return;          // não está a descer: sem previsão
  int faltam = (int)ceil(log(ALVO_GL / patamares[n - 1]) / log(r));
  if (faltam < 1) faltam = 1;
  previsaoMin = (int)(faltam * duracaoMediaCiclo);
}

void fimDeCiclo(float patamar) {
  int n = ciclo;                             // ciclos concluídos
  if (n <= MAX_CICLOS) patamares[n - 1] = patamar;
  int dur = minutosTotal - inicioCiclo;
  duracaoMediaCiclo = (duracaoMediaCiclo * (n - 1) + dur) / n;
  Serial.printf("   Ciclo %d: patamar %.2f g/L, duração %d min\n", n, patamar, dur);

  if (patamar < ALVO_GL) {
    Serial.println("   *** BACALHAU PRONTO! *** (aqui vai a notificação Telegram)");
    valvulas(false, false);
    mudarEstado(PRONTO);
    return;
  }
  if (n <= MAX_CICLOS) atualizarPrevisao(n);
  if (previsaoMin >= 0)
    Serial.printf("   Previsão: pronto em ~%d h %02d min (tempo simulado)\n",
                  previsaoMin / 60, previsaoMin % 60);
  mudarEstado(ESVAZIAR);
}

void passo() {
  float c = compensar(lerSal(), lerTemperatura());
  float t = lerTemperatura();
  bool alarmeTemp = t > TEMP_ALARME_C;

  switch (estado) {
    case ENCHER:
      valvulas(true, false);
      if (nivelCheio()) {
        valvulas(false, false);
        nHist = 0; contEstavel = 0;
        inicioCiclo = minutosTotal - minutosEstado;
        mudarEstado(DEMOLHAR);
      } else if (minutosEstado >= TIMEOUT_VALVULA) {
        valvulas(false, false); mudarEstado(ERRO);
      }
      ecra.setSegments(TXT_ENCH);
      break;

    case DEMOLHAR:
      dcdt = atualizarDcdt(c);
      if (minutosEstado >= DEMOLHA_MIN && fabs(dcdt) < LIMIAR_DCDT) contEstavel++;
      else contEstavel = 0;

      if (contEstavel >= ESTAVEL_N) {
        Serial.println("   Água saturada (dC/dt ~ 0) -> trocar");
        fimDeCiclo(c);
      } else if (minutosEstado >= DEMOLHA_MAX) {
        Serial.println("   8 h passadas -> troca forçada");
        fimDeCiclo(c);
      }
      // Ecrã alterna g/L e previsão (de 3 em 3 s), se houver previsão
      if (previsaoMin >= 0 && (minutosEstado / 3) % 2 == 1)
        mostrarHoras((previsaoMin + 59) / 60);
      else
        mostrarGL(c);
      break;

    case ESVAZIAR:
      valvulas(false, true);
      if (nivelVazio()) {
        valvulas(false, false);
        ciclo++;
        Serial.println("   >> Simula água limpa: roda o pot SAL para baixo.");
        mudarEstado(ENCHER);
      } else if (minutosEstado >= TIMEOUT_VALVULA) {
        valvulas(false, false); mudarEstado(ERRO);
      }
      ecra.setSegments(TXT_ESVA);
      break;

    case PRONTO:
      ecra.setSegments(TXT_PRON);
      break;

    case ERRO:
      valvulas(false, false);
      ecra.setSegments(TXT_ERRO);
      break;
  }

  // LEDs e buzzer
  bool alarme = alarmeTemp || estado == ERRO;
  digitalWrite(PIN_LED_VERDE, estado == PRONTO);
  digitalWrite(PIN_LED_VERM, alarme && (minutosTotal % 2 == 0));  // pisca
  buzzer(alarme);

  // Registo no monitor série (1 linha por minuto simulado)
  Serial.printf("[%4d min] %-8s ciclo %d | sal %.2f g/L | dC/dt %+.3f | T %.1f C%s\n",
                minutosTotal, NOME_ESTADO[estado], ciclo, c,
                (estado == DEMOLHAR && dcdt < 900) ? dcdt : 0.0, t,
                alarmeTemp ? "  !! ALARME TEMPERATURA" : "");

  minutosEstado++;
  minutosTotal++;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_VERM, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  analogReadResolution(12);

  servoEncher.attach(PIN_SERVO_ENCH, 500, 2400);
  servoEsvaziar.attach(PIN_SERVO_ESVZ, 500, 2400);
  valvulas(false, false);

  ecra.setBrightness(5);
  Serial.println("Fiel Amigo — simulação Wokwi. 1 s real = 1 min.");
  Serial.println("Pot SAL = sal na água (0–10 g/L). Pot TEMP = temperatura (0–15 C).");
  mudarEstado(ENCHER);
}

void loop() {
  if (millis() - ultimaAmostra >= AMOSTRA_MS) {
    ultimaAmostra = millis();
    passo();
  }
}
