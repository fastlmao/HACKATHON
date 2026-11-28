/*
 * Fiel Amigo — monitor de demolha de bacalhau (equipa Sal Q.B.)
 * Firmware de SIMULAÇÃO para o Wokwi. Versão SEM troca automática:
 * mede o sal e a temperatura, estima o tempo que falta e AVISA quando é
 * preciso trocar a água e quando o bacalhau está pronto. A troca é manual.
 *
 * O que está simulado:
 *   - Pot "SAL"  (GPIO34) faz de sensor de sal.   No real: ADS1115 canal A0.
 *   - Pot "TEMP" (GPIO35) faz de NTC (0–15 °C).    No real: ADS1115 canal A3.
 *   - Notificações (Telegram/web) aparecem no monitor série como [AVISO].
 *
 * Tempo acelerado: cada amostra (1 s real) conta como 1 minuto de demolha.
 *
 * Ciclo: DEMOLHAR -> (água saturada ou 8 h) -> TROCAR (avisa e espera)
 *        -> troca detetada (queda brusca do sal ou botão TROQUEI) -> DEMOLHAR ...
 *        quando o patamar de um ciclo fica abaixo do ALVO -> PRONTO.
 */

#include <TM1637Display.h>
#include <math.h>

// ============ PINOS ============
const int PIN_SAL        = 34;  // ADC1 (simulação)
const int PIN_TEMP       = 35;  // ADC1 (simulação)
const int PIN_BOTAO      = 4;   // botão "TROQUEI" (opcional), para GND
const int PIN_TM_CLK     = 16;
const int PIN_TM_DIO     = 17;
const int PIN_BUZZER     = 23;  // no real: via transístor PN2222
const int PIN_LED_VERDE  = 27;
const int PIN_LED_VERM   = 14;

// ============ PARÂMETROS (afinar aqui) ============
const unsigned long AMOSTRA_MS = 1000;  // 1 s real = 1 min simulado

const float SAL_MAX_GL     = 10.0;  // pot no máximo = 10 g/L
const float ALVO_GL        = 1.0;   // patamar abaixo disto = bacalhau pronto
const float LIMIAR_REL_H   = 0.05;  // saturado: sobe < 5 % do sal atual por hora
const int   JANELA_MIN     = 30;    // dC/dt por regressão linear nos últimos 30 min
const int   ESTAVEL_N      = 3;     // nº de amostras seguidas abaixo do limiar para avisar
const int   DEMOLHA_MIN    = 20;    // tempo mínimo de demolha por ciclo (min)
const int   DEMOLHA_MAX    = 480;   // aviso de troca forçado ao fim de 8 h (min)
const float FRACAO_TROCA   = 0.4;   // sal cai abaixo de 40 % do máximo do ciclo = água trocada
const float SAL_MIN_TROCA  = 0.3;   // ... e o máximo do ciclo tinha pelo menos isto (g/L)
const int   LEMBRETE_MIN   = 10;    // repete o aviso de troca de 10 em 10 min
const float TEMP_ALARME_C  = 7.0;   // acima disto: alarme (DECO: 0–7 °C)

// ============ ESTADO ============
enum Estado { DEMOLHAR, TROCAR, PRONTO };
const char* NOME_ESTADO[] = { "DEMOLHAR", "TROCAR", "PRONTO" };
Estado estado = DEMOLHAR;

TM1637Display ecra(PIN_TM_CLK, PIN_TM_DIO);

unsigned long ultimaAmostra = 0;
int   minutosEstado = 0;        // minutos desde que entrou no estado atual
int   minutosTotal  = 0;        // minutos desde o arranque
int   ciclo         = 1;
float hist[JANELA_MIN];          // histórico de leituras de sal (hist[0] = mais recente)
int   nHist = 0;
int   contEstavel = 0;
float dcdt = NAN;
float maxCiclo = 0;             // sal máximo do ciclo atual
bool  botaoPremido = false;

const int MAX_CICLOS = 20;
float patamares[MAX_CICLOS];
int   nPatamares = 0;
int   inicioCiclo = 0;          // minutosTotal no início do ciclo atual
float duracaoMediaCiclo = 0;    // min até saturar (só ciclos que saturaram)
int   nDuracoes = 0;
int   previsaoMin = -1;         // -1 = sem previsão ainda

// ============ SENSORES ============
// Sal em g/L. Real: ADS1115 A0, excitação alternada, curva de calibração.
float lerSal() {
  long soma = 0;
  for (int i = 0; i < 16; i++) soma += analogRead(PIN_SAL);
  return (soma / 16.0) / 4095.0 * SAL_MAX_GL;
}

// Temperatura em °C. Real: NTC 10K no ADS1115 A3 (equação Beta).
float lerTemperatura() {
  return analogRead(PIN_TEMP) / 4095.0 * 15.0;
}

// Compensação para 20 °C (~2 %/°C). Desligada na simulação. Ligar no real.
const bool COMPENSAR_TEMP = false;
float compensar(float c, float t) {
  return COMPENSAR_TEMP ? c / (1.0 + 0.02 * (t - 20.0)) : c;
}

// ============ AVISOS ============
// Aqui entra o Telegram e a página web. Por agora: monitor série + buzzer.
void notificar(const char* msg) {
  Serial.printf("   [AVISO -> telemóvel] %s\n", msg);
}

void bip() {
  // Wokwi tem buzzer passivo -> tone(). O real (TMB12A05) é ativo -> digitalWrite.
  tone(PIN_BUZZER, 2000, 150);
}

// ============ ECRÃ TM1637 ============
// Segmentos: A=0x01 B=0x02 C=0x04 D=0x08 E=0x10 F=0x20 G=0x40, ponto=0x80
const uint8_t TXT_TROC[] = { 0x78, 0x50, 0x5C, 0x39 };  // "troC"
const uint8_t TXT_PRON[] = { 0x73, 0x50, 0x5C, 0x54 };  // "Pron"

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

// Atualiza o histórico e devolve o declive dC/dt (g/L por min) por regressão
// linear (mínimos quadrados) sobre os últimos JANELA_MIN pontos. NAN se ainda
// não há pontos suficientes. Mais robusto ao ruído do que usar só 2 pontos.
float atualizarDcdt(float c) {
  for (int i = JANELA_MIN - 1; i > 0; i--) hist[i] = hist[i - 1];
  hist[0] = c;
  if (nHist < JANELA_MIN) nHist++;
  if (nHist < JANELA_MIN) return NAN;
  float sx = 0, sy = 0, sxx = 0, sxy = 0;
  for (int i = 0; i < nHist; i++) {
    float x = -i;                       // minutos (passado = negativo)
    sx += x; sy += hist[i]; sxx += x * x; sxy += x * hist[i];
  }
  return (nHist * sxy - sx * sy) / (nHist * sxx - sx * sx);
}

// Saturado = a água sobe menos de LIMIAR_REL_H (5 %) do sal atual por hora.
// Um limiar absoluto (0,02 g/L/min) disparava com a água a ~60 % do patamar.
bool aguaSaturada(float d, float c) {
  return !isnan(d) && d * 60.0 < LIMIAR_REL_H * c;
}

// Previsão geométrica: patamares P(n) ≈ P(n-1)·r
void atualizarPrevisao() {
  previsaoMin = -1;
  if (nPatamares < 2) return;
  float r = patamares[nPatamares - 1] / patamares[nPatamares - 2];
  if (r <= 0 || r >= 0.95) return;          // não está a descer: sem previsão
  int faltam = (int)ceil(log(ALVO_GL / patamares[nPatamares - 1]) / log(r));
  if (faltam < 1) faltam = 1;
  previsaoMin = (int)(faltam * duracaoMediaCiclo);
}

// A água foi trocada (detetado ou confirmado no botão): começa novo ciclo.
void novoCiclo(const char* motivo) {
  Serial.printf("   Água trocada (%s). Começa o ciclo %d.\n", motivo, ciclo + 1);
  ciclo++;
  inicioCiclo = minutosTotal;
  nHist = 0; contEstavel = 0; maxCiclo = 0;
  mudarEstado(DEMOLHAR);
}

// Água saturada: regista o patamar, decide entre PRONTO e TROCAR.
void fimDeCiclo(float patamar) {
  if (nPatamares < MAX_CICLOS) patamares[nPatamares++] = patamar;
  // duração até saturar (sem o tempo à espera da troca)
  duracaoMediaCiclo = (duracaoMediaCiclo * nDuracoes + minutosEstado) / (nDuracoes + 1);
  nDuracoes++;
  Serial.printf("   Ciclo %d: patamar %.2f g/L\n", ciclo, patamar);

  if (patamar < ALVO_GL) {
    notificar("Bacalhau PRONTO! Pode tirar da água.");
    bip();
    mudarEstado(PRONTO);
    return;
  }
  atualizarPrevisao();
  char msg[120];
  if (previsaoMin >= 0)
    snprintf(msg, sizeof msg, "Hora de TROCAR a água (ciclo %d, %.1f g/L). Pronto em ~%d h %02d min.",
             ciclo, patamar, previsaoMin / 60, previsaoMin % 60);
  else
    snprintf(msg, sizeof msg, "Hora de TROCAR a água (ciclo %d, %.1f g/L).", ciclo, patamar);
  notificar(msg);
  mudarEstado(TROCAR);
}

// Queda brusca do sal = alguém deitou água limpa.
bool trocaDetetada(float c) {
  return maxCiclo >= SAL_MIN_TROCA && c < FRACAO_TROCA * maxCiclo;
}

void IRAM_ATTR isrBotao() { botaoPremido = true; }

void passo() {
  float t = lerTemperatura();
  float c = compensar(lerSal(), t);
  bool alarmeTemp = t > TEMP_ALARME_C;
  bool botao = botaoPremido; botaoPremido = false;

  switch (estado) {
    case DEMOLHAR:
      // Troca antecipada (antes do aviso): também é aceite.
      // (o máximo de um ciclo que não saturou não entra na previsão)
      if (botao || trocaDetetada(c)) {
        novoCiclo(botao ? "botão" : "queda do sal, antes do aviso");
        break;
      }
      if (c > maxCiclo) maxCiclo = c;
      dcdt = atualizarDcdt(c);
      // No 1.º ciclo só começa a contar quando houver sal (bacalhau na água)
      if (ciclo == 1 && maxCiclo < SAL_MIN_TROCA) minutosEstado = 0;
      if (minutosEstado >= DEMOLHA_MIN && aguaSaturada(dcdt, c)) contEstavel++;
      else contEstavel = 0;

      if (contEstavel >= ESTAVEL_N) {
        Serial.println("   Água saturada (dC/dt ~ 0)");
        fimDeCiclo(c);
      } else if (minutosEstado >= DEMOLHA_MAX) {
        Serial.println("   8 h passadas -> aviso de troca");
        fimDeCiclo(c);
      }
      // Ecrã alterna g/L e previsão (de 3 em 3 s), se houver previsão
      if (estado == DEMOLHAR) {
        if (previsaoMin >= 0 && (minutosEstado / 3) % 2 == 1)
          mostrarHoras((previsaoMin - (minutosTotal - inicioCiclo) + 59) / 60);
        else
          mostrarGL(c);
      }
      break;

    case TROCAR:
      if (botao || trocaDetetada(c)) {
        novoCiclo(botao ? "botão" : "queda do sal");
        break;
      }
      if (minutosEstado > 0 && minutosEstado % LEMBRETE_MIN == 0) {
        notificar("Lembrete: a água ainda não foi trocada.");
      }
      if (minutosEstado % 2 == 0) bip();
      if (minutosEstado % 2) mostrarGL(c); else ecra.setSegments(TXT_TROC);
      break;

    case PRONTO:
      ecra.setSegments(TXT_PRON);
      break;
  }

  // LEDs e alarme de temperatura
  digitalWrite(PIN_LED_VERDE, estado == PRONTO);
  digitalWrite(PIN_LED_VERM, (alarmeTemp || estado == TROCAR) && (minutosTotal % 2 == 0));
  if (alarmeTemp) {
    bip();
    if (minutosTotal % LEMBRETE_MIN == 0) notificar("Água acima de 7 °C! Verifique o frigorífico.");
  }

  // Registo no monitor série (1 linha por minuto simulado)
  Serial.printf("[%4d min] %-8s ciclo %d | sal %.2f g/L | dC/dt %+.3f | T %.1f C%s\n",
                minutosTotal, NOME_ESTADO[estado], ciclo, c,
                (estado == DEMOLHAR && !isnan(dcdt)) ? dcdt : 0.0, t,
                alarmeTemp ? "  !! ALARME TEMPERATURA" : "");

  minutosEstado++;
  minutosTotal++;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_VERM, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BOTAO, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_BOTAO), isrBotao, FALLING);
  analogReadResolution(12);

  ecra.setBrightness(5);
  Serial.println("Fiel Amigo — simulação Wokwi (troca manual). 1 s real = 1 min.");
  Serial.println("Pot SAL = sal na água (0–10 g/L). Pot TEMP = temperatura (0–15 C).");
  Serial.println("Botão TROQUEI = confirmar troca (opcional: baixar o pot SAL também conta).");
  mudarEstado(DEMOLHAR);
}

void loop() {
  if (millis() - ultimaAmostra >= AMOSTRA_MS) {
    ultimaAmostra = millis();
    passo();
  }
}
