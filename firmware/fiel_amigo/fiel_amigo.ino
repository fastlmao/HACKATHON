/*
 * Fiel Amigo — sonda de demolha de bacalhau (equipa Sal Q.B.)
 * Firmware REAL: ESP32 (Arduino) + ADS1115 + sonda com 2 elétrodos e NTC.
 *
 * Mede o sal e a temperatura da água, avisa quando trocar a água e quando o
 * bacalhau está pronto (Telegram + página web + ecrã/LED/buzzer). Troca à mão.
 *
 * Bibliotecas (Gestor de Bibliotecas): "Adafruit ADS1X15", "TM1637" (Avishay Orpaz).
 * Antes de compilar: copiar config.example.h para config.h e preencher.
 *
 * Comandos no Monitor Série (115200):
 *   cal      -> mede 20 vezes e imprime K20 médio (para a tabela de calibração)
 *   troquei  -> confirma troca de água
 *   reset    -> recomeça do ciclo 1
 *   ip       -> mostra o endereço da página web
 *   tg       -> manda uma mensagem de teste pelo Telegram
 * (Sem Monitor Série: "echo ip > /dev/ttyUSB0" noutro terminal.)
 */

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <Adafruit_ADS1X15.h>
#include <TM1637Display.h>
#include <math.h>
#include <time.h>

#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#endif

// ============ PINOS (README, secção 6) ============
const int PIN_SAL       = 25;  // elétrodo de sal, via 1 kΩ; nó -> ADS1115 A0
const int PIN_COMUM     = 26;  // elétrodo comum
const int PIN_BOTAO     = 4;   // TROQUEI, para GND
const int PIN_TM_CLK    = 16;
const int PIN_TM_DIO    = 17;
const int PIN_BUZZER    = 23;  // base do PN2222 via 1 kΩ (buzzer ativo)
const int PIN_LED_VERDE = 27;
const int PIN_LED_VERM  = 14;
const int CANAL_SAL     = 0;   // ADS1115 A0
const int CANAL_NTC     = 3;   // ADS1115 A3

// ============ SENSOR ============
const float R_SERIE    = 979.0;   // ohm, medido com o multímetro (28/11)
const float VB_MIN     = 0.005;   // V: abaixo disto a sonda está fora de água
const int   N_PARES    = 16;      // pares vA/vB por leitura
const float VCC        = 3.28;    // V, medido no pino 3V3 (28/11)
const float NTC_R_FIXA = 10000.0; // 3,3 V -> 10 kΩ -> A3 -> NTC -> GND
const float NTC_R25    = 10000.0;
const float NTC_BETA   = 3950.0;  // confirmar na ficha do NTC
const float ALFA_TEMP  = 0.02;    // condutividade varia ~2 %/°C

// Calibração: K20 = R/Rw (condutância relativa, corrigida para 20 °C) -> g/L.
// Calibração de 28/11 ~19:50: sonda com estabilizador de 1,5 cm, R1 = 979 Ω, sem NTC,
// temperatura da sala. K = vB/vA médio de cada taça; interpolação por troços.
// O ponto de 10 g/L (1.03) é ESTIMADO: afinar com o comando "cal" na taça de 10.
const int   N_CAL = 4;
float CAL_K[N_CAL]  = { 0.0917, 0.382, 0.521, 1.03 };
float CAL_GL[N_CAL] = { 0.0,    2.2,   4.2,   10.0 };

// NTC fora da montagem de teste (com o A3 a flutuar lia ~65 °C falsos).
// Pôr true quando o NTC voltar a estar ligado (3V3 -> 10 kΩ -> A3 -> NTC -> GND).
const bool  USAR_NTC = false;

// ============ LÓGICA (README, secção 9) ============
float       ALVO_GL       = 1.0;   // ajustável na página web
const float LIMIAR_REL_H  = 0.05;  // saturado: sobe < 5 % do sal atual por hora
const int   JANELA_MIN    = 30;    // declive por regressão linear em 30 min
const int   ESTAVEL_N     = 3;
const int   DEMOLHA_MIN   = 20;    // min
const int   DEMOLHA_MAX   = 480;   // 8 h
const float FRACAO_TROCA  = 0.4;
const float SAL_MIN_TROCA = 0.3;
const int   LEMBRETE_MIN  = 10;
const float TEMP_ALARME_C = 7.0;
const int   SECO_AVISO_MIN = 30;   // aviso se a sonda ficar fora de água este tempo

// Modo noite (hora por NTP; só com Wi-Fi do router/hotspot e fora do MODO_DEMO):
// entre NOITE_INI_H e NOITE_FIM_H não apita nem manda lembretes; só Telegram
// nas mudanças de estado e LED a piscar. Às 22h30 avisa se a próxima troca
// cair de madrugada.
const bool  MODO_NOITE    = true;
const int   NOITE_INI_H   = 23;
const int   NOITE_FIM_H   = 8;
const char* FUSO_HORARIO  = "WET0WEST,M3.5.0/1,M10.5.0";   // Portugal continental
const unsigned long AMOSTRA_MS = MODO_DEMO ? 1000UL : 60000UL;

// ============ ESTADO ============
enum Estado { DEMOLHAR, TROCAR, PRONTO };
const char* NOME_ESTADO[] = { "DEMOLHAR", "TROCAR", "PRONTO" };
Estado estado = DEMOLHAR;

Adafruit_ADS1115 ads;
TM1637Display ecra(PIN_TM_CLK, PIN_TM_DIO);
WebServer web(80);

unsigned long ultimaAmostra = 0;
int   minutosEstado = 0, minutosTotal = 0, ciclo = 1;
float hist[JANELA_MIN];
int   nHist = 0, contEstavel = 0;
float dcdt = NAN, maxCiclo = 0;
volatile bool botaoISR = false;
bool  pedidoTroca = false;          // botão, web ou série
bool  foraDeAgua = false;
int   minutosSeco = 0;
float salAtual = 0, tempAtual = NAN, kAtual = 0;
bool  alarmeTempAtivo = false;
bool  noiteAntes = false, avisoNoiteFeito = false;

const int MAX_CICLOS = 20;
float patamares[MAX_CICLOS];
int   nPatamares = 0, inicioCiclo = 0, previsaoMin = -1;
float duracaoMediaCiclo = 0;      // min até saturar (só ciclos que saturaram)
int   nDuracoes = 0;

// Histórico para o gráfico: 1 ponto por amostra, até 24 h
const int HIST_N = 1440;
int16_t histSal[HIST_N];   // g/L × 100
int16_t histTemp[HIST_N];  // °C × 10
int histIni = 0, histCont = 0;

// ============ SENSORES ============
float lerCanal(int canal) {
  return ads.computeVolts(ads.readADC_SingleEnded(canal));
}

void eletrodosEmInput() {
  pinMode(PIN_SAL, INPUT);
  pinMode(PIN_COMUM, INPUT);
}

// Mede K = R/Rw = vB/vA. Devolve false se a sonda estiver fora de água.
bool medirK(float &k) {
  float vA = 0, vB = 0;
  pinMode(PIN_SAL, OUTPUT);
  pinMode(PIN_COMUM, OUTPUT);
  for (int i = 0; i < N_PARES; i++) {
    digitalWrite(PIN_SAL, HIGH); digitalWrite(PIN_COMUM, LOW);   // polaridade A
    delayMicroseconds(200);
    vA += lerCanal(CANAL_SAL);
    digitalWrite(PIN_SAL, LOW);  digitalWrite(PIN_COMUM, HIGH);  // polaridade B
    delayMicroseconds(200);
    vB += lerCanal(CANAL_SAL);
  }
  digitalWrite(PIN_COMUM, LOW);
  eletrodosEmInput();
  vA /= N_PARES; vB /= N_PARES;
  if (vB < VB_MIN) return false;            // seco: evita dividir por ~0
  if (vA < 0.001) vA = 0.001;               // água muito salgada: limita
  k = vB / vA;
  return true;
}

float lerTemperatura() {
  if (!USAR_NTC) return NAN;                     // sem NTC: sem compensação nem alarme
  float v = lerCanal(CANAL_NTC);
  if (v < 0.05 || v > VCC - 0.05) return NAN;   // NTC desligado ou em curto
  float r = NTC_R_FIXA * v / (VCC - v);
  float invT = 1.0 / 298.15 + log(r / NTC_R25) / NTC_BETA;
  return 1.0 / invT - 273.15;
}

float compensarK(float k, float t) {
  if (isnan(t)) return k;
  return k / (1.0 + ALFA_TEMP * (t - 20.0));
}

// Interpolação linear na tabela de calibração (extrapola nas pontas).
float kParaGL(float k) {
  int i = 1;
  while (i < N_CAL - 1 && k > CAL_K[i]) i++;
  float k0 = CAL_K[i - 1], k1 = CAL_K[i];
  float g = CAL_GL[i - 1] + (k - k0) * (CAL_GL[i] - CAL_GL[i - 1]) / (k1 - k0);
  return g < 0 ? 0 : g;
}

// ============ AVISOS ============
String urlEncode(const String& s) {
  String o; char b[4];
  for (unsigned char c : s) {
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
    else { snprintf(b, sizeof b, "%%%02X", c); o += b; }
  }
  return o;
}

void notificar(const String& msg) {
  Serial.println("   [AVISO] " + msg);
  if (strlen(TG_TOKEN) == 0 || WiFi.status() != WL_CONNECTED) return;
  WiFiClientSecure cli;
  cli.setInsecure();                         // sem verificação de certificado (protótipo)
  HTTPClient http;
  String url = String("https://api.telegram.org/bot") + TG_TOKEN +
               "/sendMessage?chat_id=" + TG_CHAT_ID + "&text=" + urlEncode("🐟 Fiel Amigo: " + msg);
  if (http.begin(cli, url)) {
    int code = http.GET();
    if (code != 200) Serial.printf("   Telegram falhou (%d)\n", code);
    http.end();
  }
}

// ============ HORA (NTP) E MODO NOITE ============
bool horaLocal(struct tm &tm) {
  return getLocalTime(&tm, 10) && tm.tm_year > 120;   // > 2020 = hora já acertada
}

bool eNoite() {
  struct tm tm;
  if (!MODO_NOITE || MODO_DEMO || !horaLocal(tm)) return false;
  return tm.tm_hour >= NOITE_INI_H || tm.tm_hour < NOITE_FIM_H;
}

void bip(int ms = 150) {
  if (eNoite()) return;                      // de noite não acorda a casa
  digitalWrite(PIN_BUZZER, HIGH); delay(ms); digitalWrite(PIN_BUZZER, LOW);
}

// ============ ECRÃ ============
const uint8_t TXT_TROC[] = { 0x78, 0x50, 0x5C, 0x39 };  // "troC"
const uint8_t TXT_PRON[] = { 0x73, 0x50, 0x5C, 0x54 };  // "Pron"
const uint8_t TXT_ERRO[] = { 0x79, 0x50, 0x50, 0x5C };  // "Erro"
const uint8_t TXT_FORA[] = { 0x40, 0x40, 0x40, 0x40 };  // "----"

void mostrarGL(float g) {               // "1.24" ou "12.4"
  uint8_t s[4];
  if (g < 10) {
    int v = constrain((int)lroundf(g * 100), 0, 999);
    s[0] = ecra.encodeDigit(v / 100) | 0x80;
    s[1] = ecra.encodeDigit((v / 10) % 10);
    s[2] = ecra.encodeDigit(v % 10);
  } else {
    int v = constrain((int)lroundf(g * 10), 0, 999);
    s[0] = ecra.encodeDigit(v / 100);
    s[1] = ecra.encodeDigit((v / 10) % 10) | 0x80;
    s[2] = ecra.encodeDigit(v % 10);
  }
  s[3] = 0;
  ecra.setSegments(s);
}

void mostrarHoras(int h) {              // "  9h"
  h = constrain(h, 0, 999);
  uint8_t s[4] = { 0, 0, 0, 0x74 };
  s[2] = ecra.encodeDigit(h % 10);
  if (h >= 10)  s[1] = ecra.encodeDigit((h / 10) % 10);
  if (h >= 100) s[0] = ecra.encodeDigit(h / 100);
  ecra.setSegments(s);
}

// ============ LÓGICA ============
void mudarEstado(Estado novo) {
  estado = novo; minutosEstado = 0;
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

void atualizarPrevisao() {
  previsaoMin = -1;
  if (nPatamares < 2) return;
  float r = patamares[nPatamares - 1] / patamares[nPatamares - 2];
  if (r <= 0 || r >= 0.95) return;
  int faltam = (int)ceil(log(ALVO_GL / patamares[nPatamares - 1]) / log(r));
  if (faltam < 1) faltam = 1;
  previsaoMin = (int)(faltam * duracaoMediaCiclo);
}

void novoCiclo(const char* motivo) {
  ciclo++;
  inicioCiclo = minutosTotal;
  nHist = 0; contEstavel = 0; maxCiclo = 0;
  notificar(String("Troca detetada (") + motivo + "). Começa o ciclo " + ciclo + ".");
  mudarEstado(DEMOLHAR);
}

// Guarda a duração até saturar (sem o tempo à espera da troca). As 8 h forçadas
// também contam: são um limite superior.
void registarDuracao() {
  duracaoMediaCiclo = (duracaoMediaCiclo * nDuracoes + minutosEstado) / (nDuracoes + 1);
  nDuracoes++;
}

void fimDeCiclo(float patamar) {
  if (nPatamares < MAX_CICLOS) patamares[nPatamares++] = patamar;
  registarDuracao();
  Serial.printf("   Ciclo %d: patamar %.2f g/L\n", ciclo, patamar);
  if (patamar < ALVO_GL) {
    notificar(String("Bacalhau PRONTO! Sal na água: ") + String(patamar, 2) + " g/L.");
    bip(600);
    mudarEstado(PRONTO);
    return;
  }
  atualizarPrevisao();
  String m = String("Hora de TROCAR a água (ciclo ") + ciclo + ", " + String(patamar, 1) + " g/L).";
  if (previsaoMin >= 0) m += String(" Pronto em ~") + (previsaoMin / 60) + " h " + (previsaoMin % 60) + " min.";
  notificar(m);
  mudarEstado(TROCAR);
}

bool trocaDetetada(float c) {
  return maxCiclo >= SAL_MIN_TROCA && c < FRACAO_TROCA * maxCiclo;
}

void reiniciar() {
  ciclo = 1; nPatamares = 0; previsaoMin = -1; duracaoMediaCiclo = 0; nDuracoes = 0;
  minutosTotal = 0; inicioCiclo = 0; nHist = 0; contEstavel = 0; maxCiclo = 0;
  histIni = 0; histCont = 0;
  mudarEstado(DEMOLHAR);
}

void guardarHistorico(float c, float t) {
  int i = (histIni + histCont) % HIST_N;
  histSal[i]  = foraDeAgua ? -1 : (int16_t)lroundf(c * 100);
  histTemp[i] = isnan(t) ? -999 : (int16_t)lroundf(t * 10);
  if (histCont < HIST_N) histCont++; else histIni = (histIni + 1) % HIST_N;
}

void IRAM_ATTR isrBotao() { botaoISR = true; }

// Avisos ligados à hora: às 22h30, se a próxima troca cair de madrugada,
// sugere trocar já; às 8h, se ficou uma troca por fazer durante a noite, lembra.
void avisosDeHorario() {
  struct tm tm;
  if (!MODO_NOITE || MODO_DEMO || !horaLocal(tm)) return;
  bool noite = eNoite();
  if (noiteAntes && !noite && estado == TROCAR)
    notificar("Bom dia! Ficou uma troca de água por fazer durante a noite.");
  noiteAntes = noite;

  if (tm.tm_hour != 22) { avisoNoiteFeito = false; return; }
  if (avisoNoiteFeito || tm.tm_min < 30 || estado != DEMOLHAR || nDuracoes == 0) return;
  avisoNoiteFeito = true;
  int falta = (int)duracaoMediaCiclo - minutosEstado;      // min até a água saturar
  time_t agora = time(nullptr);
  time_t tTroca = agora + (time_t)max(falta, 0) * 60;
  struct tm tt; localtime_r(&tTroca, &tt);
  bool deMadrugada = tt.tm_hour >= NOITE_INI_H || tt.tm_hour < NOITE_FIM_H;
  if (falta <= 30 || !deMadrugada) return;                 // perto ou já de dia: nada
  time_t tSeg = agora + (time_t)duracaoMediaCiclo * 60;
  struct tm ts; localtime_r(&tSeg, &ts);
  char m[160];
  snprintf(m, sizeof m, "A próxima troca seria por volta das %dh%02d. Troca a água agora e só "
           "precisas de voltar a trocar por volta das %dh%02d.", tt.tm_hour, tt.tm_min, ts.tm_hour, ts.tm_min);
  notificar(m);
}

void passo() {
  float t = lerTemperatura();
  float k;
  foraDeAgua = !medirK(k);
  float c = foraDeAgua ? 0 : kParaGL(compensarK(k, t));
  kAtual = foraDeAgua ? 0 : compensarK(k, t);
  salAtual = c; tempAtual = t;

  bool pedido = pedidoTroca || botaoISR;
  pedidoTroca = false; botaoISR = false;

  // Alarme de temperatura (com aviso só na transição e de 10 em 10 min)
  bool noite = eNoite();
  avisosDeHorario();

  bool alarmeTemp = !isnan(t) && t > TEMP_ALARME_C;
  if (alarmeTemp && (!alarmeTempAtivo || minutosTotal % LEMBRETE_MIN == 0))
    notificar(String("Água a ") + String(t, 1) + " °C (acima de 7 °C)! Verifique o frigorífico.");
  alarmeTempAtivo = alarmeTemp;

  minutosSeco = foraDeAgua ? minutosSeco + 1 : 0;
  if (minutosSeco == SECO_AVISO_MIN && estado != PRONTO)
    notificar("A sonda está fora de água há 30 min.");

  if (foraDeAgua && !pedido) {
    // Sonda fora de água (a trocar ou só a espreitar): não mexe no histórico nem
    // no estado. Ao voltar à água, a troca é detetada pela queda do sal.
    if (estado != PRONTO) ecra.setSegments(TXT_FORA);
  } else switch (estado) {
    case DEMOLHAR:
      if (pedido || trocaDetetada(c)) {
        // Troca antes do aviso: o ciclo não saturou, por isso o máximo não é um
        // patamar e não entra na previsão nem na duração média.
        novoCiclo(pedido ? "confirmada" : "antes do aviso");
        break;
      }
      if (c > maxCiclo) maxCiclo = c;
      dcdt = atualizarDcdt(c);
      if (ciclo == 1 && maxCiclo < SAL_MIN_TROCA) minutosEstado = 0;  // à espera do bacalhau
      if (minutosEstado >= DEMOLHA_MIN && aguaSaturada(dcdt, c)) contEstavel++;
      else contEstavel = 0;
      if (contEstavel >= ESTAVEL_N)          { Serial.println("   Água saturada"); fimDeCiclo(c); }
      else if (minutosEstado >= DEMOLHA_MAX) { Serial.println("   8 h passadas");  fimDeCiclo(c); }
      if (estado == DEMOLHAR) {
        int falta = previsaoMin - (minutosTotal - inicioCiclo);
        if (previsaoMin >= 0 && falta > 0 && (minutosEstado / 3) % 2 == 1) mostrarHoras((falta + 59) / 60);
        else mostrarGL(c);
      }
      break;

    case TROCAR:
      if (pedido || trocaDetetada(c)) { novoCiclo(pedido ? "confirmada" : "automática"); break; }
      if (!noite && minutosEstado > 0 && minutosEstado % LEMBRETE_MIN == 0)
        notificar("Lembrete: a água ainda não foi trocada.");
      if (minutosEstado % 2 == 0) { ecra.setSegments(TXT_TROC); bip(); }
      else mostrarGL(c);
      break;

    case PRONTO:
      ecra.setSegments(TXT_PRON);
      break;
  }

  digitalWrite(PIN_LED_VERDE, estado == PRONTO);
  digitalWrite(PIN_LED_VERM, (alarmeTemp || estado == TROCAR) && (minutosTotal % 2 == 0));
  if (alarmeTemp) bip();

  guardarHistorico(c, t);
  Serial.printf("[%4d min] %-8s ciclo %d | K20 %.4f | sal %.2f g/L | dC/dt %+.3f | T %.1f C%s\n",
                minutosTotal, NOME_ESTADO[estado], ciclo, kAtual, c,
                (estado == DEMOLHAR && !isnan(dcdt)) ? dcdt : 0.0, isnan(t) ? -99.0 : t,
                foraDeAgua ? "  (sonda fora de água)" : "");
  minutosEstado++;
  minutosTotal++;
}

// ============ CALIBRAÇÃO (comando "cal") ============
void calibrar() {
  Serial.println("Calibração: sonda na solução, sem mexer. 20 leituras...");
  float soma = 0, somaT = 0; int n = 0;
  for (int i = 0; i < 20; i++) {
    float k, t = lerTemperatura();
    if (medirK(k)) { soma += compensarK(k, t); somaT += isnan(t) ? 20 : t; n++; }
    delay(250);
  }
  if (n == 0) { Serial.println("Sonda fora de água."); return; }
  Serial.printf("K20 médio = %.4f  (T média %.1f C, %d leituras). Põe este valor em CAL_K.\n",
                soma / n, somaT / n, n);
}

// ============ PÁGINA WEB ============
const char PAGINA[] PROGMEM = R"HTML(<!doctype html><html lang="pt"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Fiel Amigo</title>
<style>body{font-family:system-ui,sans-serif;margin:0;padding:16px;background:#f4f1ea;color:#1d2a33}
h1{margin:0 0 4px;font-size:22px}.e{font-size:28px;font-weight:700;margin:8px 0}
.g{display:grid;grid-template-columns:1fr 1fr;gap:8px}.c{background:#fff;border-radius:12px;padding:12px}
.c b{display:block;font-size:24px}canvas{width:100%;height:220px;background:#fff;border-radius:12px;margin-top:12px}
button,select{font-size:16px;padding:10px;border-radius:10px;border:0;margin-top:12px}
button{background:#1d5f8a;color:#fff;width:100%}.TROCAR{color:#c0392b}.PRONTO{color:#1e8449}</style></head>
<body><h1>🐟 Fiel Amigo</h1><div>Sonda de demolha</div><div id="e" class="e">…</div>
<div class="g"><div class="c">Sal<b id="s">–</b>g/L</div><div class="c">Temperatura<b id="t">–</b>°C</div>
<div class="c">Ciclo<b id="ci">–</b></div><div class="c">Pronto em<b id="p">–</b></div></div>
<canvas id="g" width="600" height="220"></canvas>
<button onclick="fetch('/troquei',{method:'POST'}).then(a)">Troquei a água</button>
<select id="al" onchange="fetch('/alvo?v='+this.value,{method:'POST'})">
<option value="0.7">Pouco sal (0,7 g/L)</option><option value="1.0">Normal (1,0 g/L)</option>
<option value="1.4">Mais salgado (1,4 g/L)</option></select>
<script>
const $=id=>document.getElementById(id);
function a(){fetch('/dados').then(r=>r.json()).then(d=>{
 const txt={DEMOLHAR:'A demolhar',TROCAR:'Hora de trocar a água!',PRONTO:'Pronto! 🎉'};
 $('e').textContent=d.fora?'Sonda fora de água':txt[d.estado];$('e').className='e '+d.estado;
 $('s').textContent=d.fora?'–':d.sal.toFixed(2);$('t').textContent=d.temp==null?'–':d.temp.toFixed(1);
 $('ci').textContent=d.ciclo;$('p').textContent=d.estado=='PRONTO'?'já':(d.prev<0?'a calcular':Math.floor(d.prev/60)+' h '+(d.prev%60)+' min');
 $('al').value=d.alvo.toFixed(1);desenha(d.hs,d.ht,d.alvo);});}
function desenha(hs,ht,alvo){const c=$('g'),x=c.getContext('2d'),W=c.width,H=c.height;x.clearRect(0,0,W,H);
 const v=hs.filter(s=>s>=0),m=Math.max(2,...v)/100*1.1,n=Math.max(hs.length-1,1);
 const Y=g=>H-20-(g/m)*(H-30);x.font='12px sans-serif';x.fillStyle='#888';x.fillText(m.toFixed(1)+' g/L',4,12);
 x.strokeStyle='#1e8449';x.setLineDash([5,4]);x.beginPath();x.moveTo(0,Y(alvo));x.lineTo(W,Y(alvo));x.stroke();x.setLineDash([]);
 x.strokeStyle='#1d5f8a';x.lineWidth=2;x.beginPath();let up=false;
 hs.forEach((s,i)=>{if(s<0){up=false;return}const X=i/n*W,Yy=Y(s/100);up?x.lineTo(X,Yy):x.moveTo(X,Yy);up=true});x.stroke();}
a();setInterval(a,5000);</script></body></html>)HTML";

void webDados() {
  String j; j.reserve(histCont * 10 + 300);
  j = "{\"estado\":\"" + String(NOME_ESTADO[estado]) + "\",\"sal\":" + String(salAtual, 3) +
      ",\"temp\":" + (isnan(tempAtual) ? String("null") : String(tempAtual, 1)) +
      ",\"fora\":" + (foraDeAgua ? "true" : "false") + ",\"ciclo\":" + ciclo +
      ",\"alvo\":" + String(ALVO_GL, 2) + ",\"k\":" + String(kAtual, 4) +
      ",\"prev\":" + (previsaoMin < 0 ? -1 : max(0, previsaoMin - (minutosTotal - inicioCiclo))) +
      ",\"amostra_s\":" + (AMOSTRA_MS / 1000) + ",\"hs\":[";
  for (int i = 0; i < histCont; i++) { if (i) j += ','; j += (int)histSal[(histIni + i) % HIST_N]; }
  j += "],\"ht\":[";
  for (int i = 0; i < histCont; i++) { if (i) j += ','; j += (int)histTemp[(histIni + i) % HIST_N]; }
  j += "]}";
  web.send(200, "application/json", j);
}

void iniciarWeb() {
  web.on("/", []() { web.send_P(200, "text/html", PAGINA); });
  web.on("/dados", webDados);
  web.on("/troquei", HTTP_POST, []() { pedidoTroca = true; web.send(200, "text/plain", "ok"); });
  web.on("/alvo", HTTP_POST, []() {
    float v = web.arg("v").toFloat();
    if (v > 0.1 && v < 5) ALVO_GL = v;
    web.send(200, "text/plain", "ok");
  });
  web.begin();
}

void mostrarIP() {
  if (WiFi.status() == WL_CONNECTED)
    Serial.printf("Wi-Fi \"%s\" ligado. Página: http://%s ou http://fielamigo.local (sinal %d dBm)\n",
                  WIFI_SSID, WiFi.localIP().toString().c_str(), WiFi.RSSI());
  else if (WiFi.getMode() == WIFI_AP)
    Serial.printf("Modo AP: liga-te à rede FielAmigo (pass: bacalhau) e abre http://%s\n",
                  WiFi.softAPIP().toString().c_str());
  else
    Serial.printf("Wi-Fi \"%s\" em baixo (a tentar religar).\n", WIFI_SSID);
}

void iniciarWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Wi-Fi");
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) { delay(500); Serial.print('.'); }
  if (WiFi.status() == WL_CONNECTED) {
    configTzTime(FUSO_HORARIO, "pool.ntp.org");   // hora para o modo noite
    Serial.printf("\nLigado. Abre http://%s ou http://fielamigo.local\n", WiFi.localIP().toString().c_str());
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.softAP("FielAmigo", "bacalhau");
    Serial.printf("\nSem Wi-Fi. Liga-te à rede FielAmigo (pass: bacalhau) e abre http://%s\n",
                  WiFi.softAPIP().toString().c_str());
  }
  if (MDNS.begin("fielamigo")) MDNS.addService("http", "tcp", 80);
}

// ============ ARRANQUE ============
void setup() {
  Serial.begin(115200);
  delay(300);
  eletrodosEmInput();
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_VERM, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BOTAO, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_BOTAO), isrBotao, FALLING);
  ecra.setBrightness(5);

  Wire.begin(21, 22);
  if (!ads.begin(0x48)) {
    Serial.println("ERRO: ADS1115 não encontrado (SDA 21, SCL 22, VDD 3V3, ADDR GND).");
    ecra.setSegments(TXT_ERRO);
    digitalWrite(PIN_LED_VERM, HIGH);
    while (true) delay(1000);
  }
  ads.setGain(GAIN_ONE);                 // ±4,096 V
  ads.setDataRate(RATE_ADS1115_860SPS);

  iniciarWiFi();
  iniciarWeb();
  Serial.println(MODO_DEMO ? "MODO DEMO: 1 s = 1 min." : "1 leitura por minuto.");
  notificar("Ligado. Mete a sonda na água com o bacalhau.");
  mudarEstado(DEMOLHAR);
}

void loop() {
  web.handleClient();

  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n'); cmd.trim();
    if (cmd == "cal") calibrar();
    else if (cmd == "troquei") pedidoTroca = true;
    else if (cmd == "reset") reiniciar();
    else if (cmd == "ip") mostrarIP();
    else if (cmd == "tg") {
      if (strlen(TG_TOKEN) == 0) Serial.println("Telegram desligado (TG_TOKEN vazio no config.h).");
      else notificar("Teste: o Telegram está a funcionar.");
    }
  }

  if (millis() - ultimaAmostra >= AMOSTRA_MS || ultimaAmostra == 0) {
    ultimaAmostra = millis();
    passo();
  }
}
