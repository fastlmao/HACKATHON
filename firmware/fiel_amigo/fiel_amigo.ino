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
 * Os mesmos comandos funcionam na consola da página web.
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
// Calibração de 29/11 ~04:20: sonda de 2 parafusos M8 inox (<1 cm entre si, ~2 cm
// de rosca na água), R1 = 979 Ω, sem NTC, sala. K = vB/vA médio (1 leitura/10 s,
// firmware/baseline_parafusos). Soluções por colher/diluição, sem balança (±20 %).
// Acima de ~3 g/L a curva achata (4,5 g/L deu K ~8,5, ruidoso, e ficou de fora;
// 7,5 g/L deu ~11,3): entre 3 e 7,5 o valor é grosseiro, acima de 7,5 a página
// mostra "> 7.5". Serve para tendências, não para precisão.
// O ponto 0 g/L (0,51) foi medido antes das taças salgadas: refazer com água nova.
const int   N_CAL = 4;
float CAL_K[N_CAL]  = { 0.51, 4.19, 8.21, 11.3 };
float CAL_GL[N_CAL] = { 0.0,  1.5,  3.0,  7.5  };
const float GL_MAX_FIAVEL = 7.5;   // acima disto a página mostra "> 7.5"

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

// ============ CONSOLA (Serial + cópia para a página web) ============
// Tudo o que se imprime com con.print/printf/println vai para a série E fica
// guardado nas últimas LOG_N linhas, que a página lê em /log (consola ao vivo).
const int LOG_N = 80, LOG_W = 160;
char     logLin[LOG_N][LOG_W];
uint32_t logT[LOG_N];               // millis() de cada linha
uint32_t logSeq = 0;                // n.º de linhas já fechadas
char     logAtual[LOG_W];
int      logLen = 0;
bool     soNaPagina = false;        // true: escreve só na consola da página (não na série)

class Consola : public Print {
 public:
  size_t write(uint8_t c) override {
    if (!soNaPagina) Serial.write(c);
    if (c == '\r') return 1;
    if (c == '\n') {
      logAtual[logLen] = 0;
      int i = logSeq % LOG_N;
      memcpy(logLin[i], logAtual, logLen + 1);
      logT[i] = millis();
      logSeq++; logLen = 0;
      return 1;
    }
    if (logLen < LOG_W - 1) logAtual[logLen++] = c;
    return 1;
  }
  size_t write(const uint8_t* b, size_t n) override {
    for (size_t i = 0; i < n; i++) write(b[i]);
    return n;
  }
};
Consola con;

// Leitura "ao vivo" de 10 em 10 s: só para a página e para a consola.
// A lógica (trocas, pronto, previsão) continua a usar 1 leitura por minuto.
const unsigned long VIVO_MS = 10000UL;
const int VIVO_N = 90;              // 90 × 10 s = 15 min no gráfico "Ao vivo"
int16_t vivoSal[VIVO_N];            // g/L × 100 (-1 = fora de água)
int vivoIni = 0, vivoCont = 0;
unsigned long ultimaVivo = 0;
String cmdPendente = "";            // comando escrito na página (corre no loop)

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
float ultVA = 0, ultVB = 0;               // última leitura em bruto (diagnóstico)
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
  ultVA = vA; ultVB = vB;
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

// Interpolação linear na tabela de calibração. Acima do último ponto não
// extrapola (a sonda satura e daria valores absurdos): fica no máximo da tabela.
float kParaGL(float k) {
  if (k >= CAL_K[N_CAL - 1]) return CAL_GL[N_CAL - 1];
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
  con.println("   [AVISO] " + msg);
  if (strlen(TG_TOKEN) == 0 || WiFi.status() != WL_CONNECTED) return;
  WiFiClientSecure cli;
  cli.setInsecure();                         // sem verificação de certificado (protótipo)
  HTTPClient http;
  String url = String("https://api.telegram.org/bot") + TG_TOKEN +
               "/sendMessage?chat_id=" + TG_CHAT_ID + "&text=" + urlEncode("🐟 Fiel Amigo: " + msg);
  if (http.begin(cli, url)) {
    int code = http.GET();
    if (code != 200) con.printf("   Telegram falhou (%d)\n", code);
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
  con.printf(">> [%4d min] Estado: %s\n", minutosTotal, NOME_ESTADO[novo]);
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
  con.printf("   Ciclo %d: patamar %.2f g/L\n", ciclo, patamar);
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

void guardarVivo(float c, bool fora) {
  int i = (vivoIni + vivoCont) % VIVO_N;
  vivoSal[i] = fora ? -1 : (int16_t)lroundf(c * 100);
  if (vivoCont < VIVO_N) vivoCont++; else vivoIni = (vivoIni + 1) % VIVO_N;
}

void leituraAoVivo() {
  float t = lerTemperatura();
  float k;
  bool fora = !medirK(k);
  float k20 = fora ? 0 : compensarK(k, t);
  float c = fora ? 0 : kParaGL(k20);
  foraDeAgua = fora; kAtual = k20; salAtual = c; tempAtual = t;
  guardarVivo(c, fora);
  soNaPagina = true;                 // leituras de 10 s: só na página, para não encher a série
  if (fora) con.printf("  ~ sonda fora de água (vA %.3f V, vB %.4f V)\n", ultVA, ultVB);
  else con.printf("  ~ vA %.3f vB %.3f | K20 %.4f | sal %.2f g/L%s\n", ultVA, ultVB, k20, c,
                  isnan(t) ? "" : (String(" | T ") + String(t, 1) + " C").c_str());
  soNaPagina = false;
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
  guardarVivo(c, foraDeAgua);
  ultimaVivo = millis();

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
      if (contEstavel >= ESTAVEL_N)          { con.println("   Água saturada"); fimDeCiclo(c); }
      else if (minutosEstado >= DEMOLHA_MAX) { con.println("   8 h passadas");  fimDeCiclo(c); }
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
  con.printf("[%4d min] %-8s ciclo %d | K20 %.4f | sal %.2f g/L | dC/dt %+.3f | T %.1f C%s\n",
                minutosTotal, NOME_ESTADO[estado], ciclo, kAtual, c,
                (estado == DEMOLHAR && !isnan(dcdt)) ? dcdt : 0.0, isnan(t) ? -99.0 : t,
                foraDeAgua ? "  (sonda fora de água)" : "");
  minutosEstado++;
  minutosTotal++;
}

// ============ CALIBRAÇÃO (comando "cal") ============
void calibrar() {
  con.println("Calibração: sonda na solução, sem mexer. 20 leituras...");
  float soma = 0, somaT = 0; int n = 0;
  for (int i = 0; i < 20; i++) {
    float k, t = lerTemperatura();
    if (medirK(k)) { soma += compensarK(k, t); somaT += isnan(t) ? 20 : t; n++; }
    delay(250);
  }
  if (n == 0) { con.println("Sonda fora de água."); return; }
  con.printf("K20 médio = %.4f  (T média %.1f C, %d leituras). Põe este valor em CAL_K.\n",
                soma / n, somaT / n, n);
}

// ============ PÁGINA WEB ============
const char PAGINA[] PROGMEM = R"HTML(<!doctype html><html lang="pt"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Fiel Amigo</title>
<style>
:root{--bg:#eef2f4;--card:#fff;--ink:#14212b;--mut:#6b7c88;--line:#dde4e9;--sal:#1f6fb2;--temp:#d9822b;--ok:#1e8a57;--warn:#c8402f;--alvo:#1e8a57;--term:#0e1620;--termink:#cfe3f2;--termmut:#5d7487;--acc:#1f6fb2;--accink:#fff}
@media (prefers-color-scheme:dark){:root{--bg:#0b1218;--card:#131d26;--ink:#e3ecf2;--mut:#8aa0b0;--line:#22313d;--sal:#5fb0f0;--temp:#f0a95a;--ok:#46c487;--warn:#f0705e;--alvo:#46c487;--term:#070c11;--termink:#cfe3f2;--termmut:#56707f;--acc:#5fb0f0;--accink:#06131d}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.4 system-ui,-apple-system,"Segoe UI",sans-serif}
.w{max-width:1100px;margin:0 auto;padding:16px}
header{display:flex;align-items:center;gap:12px;flex-wrap:wrap;margin-bottom:14px}
.logo{width:42px;height:42px;border-radius:12px;background:var(--acc);display:grid;place-items:center;font-size:24px}
h1{margin:0;font-size:20px}.sub{color:var(--mut);font-size:13px}
.chips{margin-left:auto;display:flex;gap:6px;flex-wrap:wrap}
.chip{font-size:12px;padding:4px 10px;border-radius:99px;background:var(--card);border:1px solid var(--line);color:var(--mut);white-space:nowrap}
.chip.on{color:var(--ok)}.chip.off{color:var(--warn)}
.hero{display:grid;grid-template-columns:1.3fr 1fr;gap:12px}
.card{background:var(--card);border:1px solid var(--line);border-radius:16px;padding:16px}
.est{font-size:13px;text-transform:uppercase;letter-spacing:.06em;color:var(--mut)}
.estado{font-size:30px;font-weight:750;margin:2px 0 10px}.estado.TROCAR{color:var(--warn)}.estado.PRONTO{color:var(--ok)}
.big{display:flex;align-items:baseline;gap:8px}.big b{font-size:64px;font-weight:800;letter-spacing:-.02em;font-variant-numeric:tabular-nums;color:var(--sal)}
.big span{color:var(--mut)}
.bar{height:10px;border-radius:99px;background:var(--line);position:relative;margin:14px 0 6px;overflow:visible}
.bar i{position:absolute;left:0;top:0;bottom:0;border-radius:99px;background:var(--sal);transition:width .6s}
.bar u{position:absolute;top:-5px;bottom:-5px;width:2px;background:var(--alvo)}
.legend{display:flex;justify-content:space-between;font-size:12px;color:var(--mut)}
.tags{display:flex;gap:8px;flex-wrap:wrap;margin:4px 0 2px}
.tag{font-size:14px;font-weight:650;padding:6px 12px;border-radius:10px;background:var(--bg);border:1px solid var(--line)}
.tag.doce{color:var(--sal)}.tag.ok{color:var(--ok)}.tag.sal{color:var(--temp)}.tag.muito{color:var(--warn)}
.tag.up{color:var(--warn)}.tag.down{color:var(--ok)}.tag.flat{color:var(--mut)}
.kpis{display:grid;grid-template-columns:1fr 1fr;gap:10px}
.kpi{background:var(--bg);border-radius:12px;padding:10px 12px}.kpi small{color:var(--mut);font-size:12px}
.kpi b{display:block;font-size:22px;font-variant-numeric:tabular-nums}
.acts{display:flex;gap:8px;margin-top:12px;flex-wrap:wrap}
button,select,input{font:inherit;border-radius:10px;border:1px solid var(--line);padding:9px 12px;background:var(--card);color:var(--ink)}
button{cursor:pointer}button.p{background:var(--acc);border-color:var(--acc);color:var(--accink);font-weight:600;flex:1}
.grid2{display:grid;grid-template-columns:1fr 1fr;gap:12px;margin-top:12px}
.ct{display:flex;align-items:baseline;justify-content:space-between;margin-bottom:6px}.ct h2{font-size:15px;margin:0}.ct span{font-size:12px;color:var(--mut)}
canvas{width:100%;height:210px;display:block}
.term{background:var(--term);border-radius:16px;margin-top:12px;overflow:hidden;border:1px solid var(--line)}
.tb{display:flex;align-items:center;gap:8px;padding:10px 14px;color:var(--termmut);font-size:13px;border-bottom:1px solid #1c2a36;flex-wrap:wrap}
.dots i{display:inline-block;width:10px;height:10px;border-radius:50%;margin-right:5px;background:#3a4a57}
.dots i:nth-child(1){background:#e5534b}.dots i:nth-child(2){background:#d6a443}.dots i:nth-child(3){background:#4fb06a}
.tb label{display:flex;gap:5px;align-items:center;cursor:pointer}
#log{height:320px;overflow:auto;padding:10px 14px;font:12.5px/1.5 ui-monospace,"JetBrains Mono",Menlo,Consolas,monospace;color:var(--termink);white-space:pre-wrap;word-break:break-word}
#log .t{color:var(--termmut)}#log .v{color:#7f97a8}#log .a{color:#ffd479}#log .e{color:#9fe0b6;font-weight:600}#log .x{color:#ff8a7a}#log .c{color:#7cc4ff}
.cmd{display:flex;gap:6px;padding:10px 14px;border-top:1px solid #1c2a36;flex-wrap:wrap}
.cmd input{flex:1;min-width:140px;background:#0b131b;border-color:#1c2a36;color:var(--termink);font-family:ui-monospace,Menlo,monospace}
.cmd button{background:#14212c;border-color:#1c2a36;color:var(--termink);font-family:ui-monospace,Menlo,monospace;font-size:13px;padding:8px 10px}
.foot{color:var(--mut);font-size:12px;text-align:center;margin:14px 0 4px}
@media (max-width:760px){.hero,.grid2{grid-template-columns:1fr}.big b{font-size:52px}.chips{margin-left:0}}
</style></head><body><div class="w">
<header><div class="logo">🐟</div><div><h1>Fiel Amigo</h1><div class="sub">Sonda de demolha de bacalhau · Sal Q.B.</div></div>
<div class="chips"><span class="chip" id="cn">a ligar…</span><span class="chip" id="wf">Wi-Fi</span><span class="chip" id="tg">Telegram</span><span class="chip" id="up">–</span></div></header>

<div class="hero">
 <div class="card"><div class="est">Estado</div><div class="estado" id="e">…</div>
  <div class="big"><b id="s">–</b><span>g/L de sal na água</span></div>
  <div class="tags"><span class="tag" id="ag">–</span><span class="tag" id="td">–</span></div>
  <div class="bar"><i id="bi"></i><u id="bu"></u></div>
  <div class="legend"><span>0</span><span id="la">alvo –</span><span id="lm">–</span></div>
  <div class="acts"><button class="p" onclick="post('/troquei').then(()=>{toast('Troca registada')})">Troquei a água</button>
  <select id="al" onchange="post('/alvo?v='+this.value)"><option value="0.7">Pouco sal · 0,7</option><option value="1.0">Normal · 1,0</option><option value="1.4">Mais salgado · 1,4</option></select></div>
 </div>
 <div class="card kpis">
  <div class="kpi"><small>Temperatura</small><b id="t">–</b></div>
  <div class="kpi"><small>Pronto em</small><b id="p">–</b></div>
  <div class="kpi"><small>Ciclo de água</small><b id="ci">–</b></div>
  <div class="kpi"><small>Tempo neste estado</small><b id="me">–</b></div>
  <div class="kpi"><small>Subida do sal</small><b id="dc">–</b></div>
  <div class="kpi"><small>K20 (condutância rel.)</small><b id="k">–</b></div>
 </div>
</div>

<div class="grid2">
 <div class="card"><div class="ct"><h2>Tendência ao vivo</h2><span id="vl">últimos 15 min</span></div><canvas id="cv"></canvas></div>
 <div class="card"><div class="ct"><h2>Sal por ciclo</h2><span>pico de cada água vs. alvo</span></div><canvas id="cp"></canvas></div>
</div>
<div class="card" style="margin-top:12px"><div class="ct"><h2>Histórico</h2><span><b style="color:var(--sal)">━</b> sal (g/L) &nbsp; <b style="color:var(--temp)">━</b> temperatura (°C)</span></div><canvas id="ch" style="height:240px"></canvas></div>

<div class="term"><div class="tb"><span class="dots"><i></i><i></i><i></i></span><span>Consola série · ao vivo</span>
 <label style="margin-left:auto"><input type="checkbox" id="fv" checked> leituras de 10 s</label><label><input type="checkbox" id="as" checked> seguir</label></div>
 <div id="log"></div>
 <form class="cmd" onsubmit="cmd(ci2.value);ci2.value='';return false"><input id="ci2" placeholder="comando (ajuda, ip, tg, cal, troquei, reset)" autocomplete="off">
 <button type="button" onclick="cmd('ip')">ip</button><button type="button" onclick="cmd('tg')">tg</button><button type="button" onclick="cmd('cal')">cal</button><button type="button" onclick="cmd('ajuda')">ajuda</button></form>
</div>
<div class="foot" id="ft">Atualiza sozinho · página servida pelo ESP32</div>
</div>
<script>
const $=id=>document.getElementById(id),css=v=>getComputedStyle(document.documentElement).getPropertyValue(v).trim();
const EST={DEMOLHAR:'A demolhar',TROCAR:'Hora de trocar a água!',PRONTO:'Pronto a cozinhar 🎉'};
let D=null,seq=0,okAt=0;
function post(u){return fetch(u,{method:'POST'})}
function cmd(c){c=c.trim();if(c)post('/cmd?c='+encodeURIComponent(c)).then(pollLog)}
function toast(m){$('ft').textContent=m;setTimeout(()=>$('ft').textContent='Atualiza sozinho · página servida pelo ESP32',2500)}
function hm(m){m=Math.max(0,Math.round(m));return m<60?m+' min':Math.floor(m/60)+' h '+String(m%60).padStart(2,'0')}
function dur(s){const d=Math.floor(s/86400),h=Math.floor(s%86400/3600),m=Math.floor(s%3600/60);return (d?d+'d ':'')+(h?h+'h ':'')+m+'min'}
function chip(id,txt,on){const c=$(id);c.textContent=txt;c.className='chip '+(on===true?'on':on===false?'off':'')}
function dados(){fetch('/dados').then(r=>r.json()).then(d=>{D=d;okAt=Date.now();
 chip('cn','● ligado',true);
 chip('wf',d.ap?'Rede FielAmigo (AP)':'Wi-Fi '+d.rssi+' dBm',d.ap?null:d.rssi>-75);
 chip('tg',d.tg?'Telegram ativo':'Telegram desligado',d.tg);chip('up','ligado há '+dur(d.up));
 const e=$('e');e.textContent=d.fora?'Sonda fora de água':EST[d.estado];e.className='estado '+d.estado;
 d.vsS=suave(d.vs);const ult=d.vsS.length?d.vsS[d.vsS.length-1]:null;if(ult!=null)d.sal=ult;
 $('s').textContent=d.fora?'–':(d.sal>=d.gl_max-0.05?'> '+d.gl_max:d.sal.toFixed(2));
 tags(d);
 const mx=Math.max(2,Math.ceil((Math.max(d.sal,...d.pat,d.alvo*2))*1.2));
 $('bi').style.width=Math.min(100,(d.fora?0:d.sal)/mx*100)+'%';$('bu').style.left=(d.alvo/mx*100)+'%';
 $('la').textContent='alvo '+d.alvo.toFixed(1)+' g/L';$('lm').textContent=mx+' g/L';
 $('t').textContent=d.temp==null?'sem NTC':d.temp.toFixed(1)+' °C';
 $('p').textContent=d.estado=='PRONTO'?'já!':(d.prev<0?'a aprender…':hm(d.prev));
 $('ci').textContent=d.ciclo+'.ª água';$('me').textContent=hm(d.min_estado);
 $('dc').textContent=d.dcdt==null?'a medir…':(d.sal>0.05?(d.dcdt*60/d.sal*100).toFixed(1)+' %/h':(d.dcdt*60).toFixed(2)+' g/L/h');
 $('k').textContent=d.k.toFixed(4);
 if(document.activeElement!==$('al'))$('al').value=d.alvo.toFixed(1);
 $('vl').textContent=d.demo?'modo demo (1 s = 1 min)':'1 leitura a cada '+d.vivo_s+' s';
 desenhar();}).catch(()=>{if(Date.now()-okAt>12000)chip('cn','● sem ligação',false)})}
// Água: doce / pouco sal (abaixo do alvo) / com sal / muito salgada.
// Tendência: regressão nos últimos 6 pontos ao vivo; só conta se a variação
// nessa janela passar 0,1 g/L e 5 % do valor (o ruído da sonda é ~±2 %).
function tags(d){const a=$('ag'),t=$('td');
 if(d.fora){a.textContent='Sonda fora de água';a.className='tag';t.textContent='';t.style.display='none';return}
 t.style.display='';const s=d.sal;
 if(s<0.3){a.textContent='💧 Água doce (sem sal)';a.className='tag doce'}
 else if(s<d.alvo){a.textContent='✓ Pouco sal (abaixo do alvo)';a.className='tag ok'}
 else if(s<=3){a.textContent='🧂 Água com sal';a.className='tag sal'}
 else{a.textContent='🧂🧂 Muito salgada';a.className='tag muito'}
 const v=[];for(let i=d.vsS.length-1;i>=0&&v.length<6;i--){if(d.vsS[i]==null)break;v.unshift(d.vsS[i])}
 if(v.length<4){t.textContent='… a medir tendência';t.className='tag flat';return}
 const n=v.length,mx=(n-1)/2,my=v.reduce((p,c)=>p+c,0)/n;let sxy=0,sxx=0;v.forEach((y,i)=>{sxy+=(i-mx)*(y-my);sxx+=(i-mx)*(i-mx)});
 const delta=sxy/sxx*(n-1),lim=Math.max(0.1,0.05*my);
 if(delta>lim){t.textContent='↗ A subir (a sair sal)';t.className='tag up'}
 else if(delta<-lim){t.textContent='↘ A descer';t.className='tag down'}
 else{t.textContent='→ Estável';t.className='tag flat'}}
function esc(s){return s.replace(/[&<>]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;'}[c]))}
function cls(s){if(/^\s*~/.test(s))return'v';if(/AVISO/.test(s))return'a';if(/^>>/.test(s))return'e';if(/ERRO|falhou/.test(s))return'x';if(/^>/.test(s))return'c';return''}
function pollLog(){fetch('/log?desde='+seq).then(r=>r.json()).then(j=>{if(!j.l.length){seq=j.seq;return}
 const L=$('log'),base=Date.now()-j.agora;let h='';
 for(const [t,s] of j.l){const c=cls(s),d=new Date(base+t);
  h+='<div class="'+c+'"'+(c=='v'&&!$('fv').checked?' style="display:none"':'')+'><span class="t">'+d.toTimeString().slice(0,8)+'  </span>'+esc(s)+'</div>'}
 L.insertAdjacentHTML('beforeend',h);while(L.children.length>400)L.firstChild.remove();
 if($('as').checked)L.scrollTop=L.scrollHeight;seq=j.seq}).catch(()=>{})}
$('fv').onchange=()=>{for(const n of $('log').querySelectorAll('.v'))n.style.display=$('fv').checked?'':'none'};
function prep(c){const r=c.getBoundingClientRect(),p=devicePixelRatio||1;c.width=r.width*p;c.height=r.height*p;const x=c.getContext('2d');x.scale(p,p);return [x,r.width,r.height]}
function eixos(x,W,H,P,mx,un,lab){x.font='11px system-ui';x.fillStyle=css('--mut');x.strokeStyle=css('--line');x.lineWidth=1;
 for(let i=0;i<=4;i++){const v=mx*i/4,y=P.t+(H-P.t-P.b)*(1-i/4);x.beginPath();x.moveTo(P.l,y);x.lineTo(W-P.r,y);x.stroke();x.fillText(v.toFixed(mx<5?1:0),4,y+4)}
 x.fillText(un,4,10);lab.forEach(([f,t])=>{const X=P.l+(W-P.l-P.r)*f;x.textAlign=f>.9?'right':f<.1?'left':'center';x.fillText(t,X,H-4)});x.textAlign='left'}
function linha(x,arr,W,H,P,mx,cor,lw){const n=Math.max(arr.length-1,1);x.strokeStyle=cor;x.lineWidth=lw||2;x.lineJoin='round';x.beginPath();let up=false,last=null;
 arr.forEach((v,i)=>{if(v==null){up=false;return}const X=P.l+(W-P.l-P.r)*i/n,Y=P.t+(H-P.t-P.b)*(1-Math.min(v,mx)/mx);up?x.lineTo(X,Y):x.moveTo(X,Y);up=true;last=[X,Y]});x.stroke();return last}
function alvoL(x,W,H,P,mx,a){const Y=P.t+(H-P.t-P.b)*(1-a/mx);x.strokeStyle=css('--alvo');x.setLineDash([5,4]);x.beginPath();x.moveTo(P.l,Y);x.lineTo(W-P.r,Y);x.stroke();x.setLineDash([]);x.fillStyle=css('--alvo');x.fillText('alvo',W-P.r-26,Y-4)}
// Suavização para os gráficos: mediana das últimas 5 leituras (tira picos
// isolados, p.ex. um grão de sal a passar entre os parafusos) seguida de média
// das últimas 3. Uma falha isolada (fora de água 1 leitura) é ignorada.
function suave(raw){const a=raw.map(s=>s<0?null:s/100),o=[],buf=[];
 for(let i=0;i<a.length;i++){let v=a[i];
  if(v==null){const prev=a[i-1],next=a[i+1];if(prev!=null&&next!=null&&next!==undefined){o.push(o[o.length-1]);continue}buf.length=0;o.push(null);continue}
  buf.push(v);if(buf.length>5)buf.shift();const m=buf.slice().sort((x,y)=>x-y)[buf.length>>1];o.push(m)}
 const r=[];for(let i=0;i<o.length;i++){if(o[i]==null){r.push(null);continue}let s=0,n=0;for(let j=i;j>i-3&&j>=0&&o[j]!=null;j--){s+=o[j];n++}r.push(s/n)}return r}
function desenhar(){if(!D)return;const P={l:30,r:10,t:24,b:20};
 {const [x,W,H]=prep($('cv'));const v=D.vsS||suave(D.vs);const mx=Math.max(D.alvo*2,...v.filter(a=>a!=null))>3?8:4;
  eixos(x,W,H,P,mx,'g/L',[[0,'-'+Math.round(D.vs.length*D.vivo_s/60)+' min'],[1,'agora']]);alvoL(x,W,H,P,mx,D.alvo);
  const l=linha(x,v,W,H,P,mx,css('--sal'),2.5);if(l){x.fillStyle=css('--sal');x.beginPath();x.arc(l[0],l[1],4,0,7);x.fill()}}
 {const [x,W,H]=prep($('cp'));const p=D.pat.slice();if(D.estado!='PRONTO'&&!D.fora)p.push(D.sal);const mx=Math.max(D.alvo*2,...p)*1.2;
  eixos(x,W,H,P,mx,'g/L',[]);const n=Math.max(p.length,4),bw=(W-P.l-P.r)/n;
  p.forEach((v,i)=>{const h=(H-P.t-P.b)*v/mx,X=P.l+i*bw+bw*.18,Y=H-P.b-h;const atual=i==D.pat.length;
   x.fillStyle=v<D.alvo?css('--ok'):css('--sal');x.globalAlpha=atual?.45:1;x.beginPath();x.roundRect?x.roundRect(X,Y,bw*.64,h,6):x.rect(X,Y,bw*.64,h);x.fill();x.globalAlpha=1;
   x.fillStyle=css('--mut');x.textAlign='center';x.fillText((i+1)+'.ª'+(atual?' (agora)':''),X+bw*.32,H-4);x.fillText(v.toFixed(2),X+bw*.32,Y-4);x.textAlign='left'});
  if(!p.length){x.fillStyle=css('--mut');x.fillText('Ainda sem ciclos completos',P.l+10,H/2)}alvoL(x,W,H,P,mx,D.alvo)}
 {const [x,W,H]=prep($('ch'));const P2={l:30,r:34,t:24,b:20};const s=suave(D.hs),t=D.ht.map(a=>a<=-999?null:a/10);
  const mx=Math.max(D.alvo*2,...s.filter(a=>a!=null))>3?8:4;const min=D.hs.length*D.amostra_s/60;
  eixos(x,W,H,P2,mx,'g/L',[[0,min>0?'-'+hm(min):''],[1,'agora']]);alvoL(x,W,H,P2,mx,D.alvo);
  const tv=t.filter(a=>a!=null);if(tv.length){const tm=Math.max(10,...tv)*1.2;x.fillStyle=css('--temp');x.textAlign='right';for(let i=0;i<=4;i++)x.fillText((tm*i/4).toFixed(0)+'°',W-2,P2.t+(H-P2.t-P2.b)*(1-i/4)+4);x.textAlign='left';linha(x,t,W,H,P2,tm,css('--temp'),1.5)}
  linha(x,s,W,H,P2,mx,css('--sal'),2);if(!s.length){x.fillStyle=css('--mut');x.fillText('À espera da primeira leitura…',P2.l+10,H/2)}}}
addEventListener('resize',desenhar);
dados();pollLog();setInterval(dados,4000);setInterval(pollLog,1500);
</script></body></html>)HTML";

void webDados() {
  String j; j.reserve(histCont * 10 + 300);
  j = "{\"estado\":\"" + String(NOME_ESTADO[estado]) + "\",\"sal\":" + String(salAtual, 3) +
      ",\"temp\":" + (isnan(tempAtual) ? String("null") : String(tempAtual, 1)) +
      ",\"fora\":" + (foraDeAgua ? "true" : "false") + ",\"ciclo\":" + ciclo +
      ",\"alvo\":" + String(ALVO_GL, 2) + ",\"k\":" + String(kAtual, 4) +
      ",\"prev\":" + (previsaoMin < 0 ? -1 : max(0, previsaoMin - (minutosTotal - inicioCiclo))) +
      ",\"amostra_s\":" + (AMOSTRA_MS / 1000) + ",\"vivo_s\":" + (VIVO_MS / 1000) +
      ",\"dcdt\":" + ((estado == DEMOLHAR && !isnan(dcdt)) ? String(dcdt, 4) : String("null")) +
      ",\"min_estado\":" + minutosEstado +
      ",\"rssi\":" + WiFi.RSSI() + ",\"ap\":" + (WiFi.getMode() == WIFI_AP ? "true" : "false") +
      ",\"tg\":" + (strlen(TG_TOKEN) ? "true" : "false") + ",\"demo\":" + (MODO_DEMO ? "true" : "false") +
      ",\"up\":" + (millis() / 1000) + ",\"gl_max\":" + String(GL_MAX_FIAVEL, 1) + ",\"pat\":[";
  for (int i = 0; i < nPatamares; i++) { if (i) j += ','; j += String(patamares[i], 2); }
  j += "],\"vs\":[";
  for (int i = 0; i < vivoCont; i++) { if (i) j += ','; j += (int)vivoSal[(vivoIni + i) % VIVO_N]; }
  j += "],\"hs\":[";
  for (int i = 0; i < histCont; i++) { if (i) j += ','; j += (int)histSal[(histIni + i) % HIST_N]; }
  j += "],\"ht\":[";
  for (int i = 0; i < histCont; i++) { if (i) j += ','; j += (int)histTemp[(histIni + i) % HIST_N]; }
  j += "]}";
  web.send(200, "application/json", j);
}

// Linhas novas da consola: /log?desde=N -> {"seq":..,"agora":ms,"l":[[ms,"texto"],..]}
void webLog() {
  uint32_t desde = web.arg("desde").toInt();
  if (desde > logSeq) desde = 0;                       // o ESP32 reiniciou
  if (logSeq - desde > (uint32_t)LOG_N) desde = logSeq - LOG_N;
  String j; j.reserve((logSeq - desde) * 80 + 60);
  j = "{\"seq\":" + String(logSeq) + ",\"agora\":" + String(millis()) + ",\"l\":[";
  for (uint32_t n = desde; n < logSeq; n++) {
    int i = n % LOG_N;
    if (n > desde) j += ',';
    j += "[" + String(logT[i]) + ",\"";
    for (const char* c = logLin[i]; *c; c++) {
      if (*c == '"' || *c == '\\') { j += '\\'; j += *c; }
      else if ((uint8_t)*c < 0x20) j += ' ';
      else j += *c;
    }
    j += "\"]";
  }
  j += "]}";
  web.send(200, "application/json", j);
}

void iniciarWeb() {
  web.on("/", []() { web.send_P(200, "text/html", PAGINA); });
  web.on("/dados", webDados);
  web.on("/log", webLog);
  web.on("/cmd", HTTP_POST, []() { cmdPendente = web.arg("c"); web.send(200, "text/plain", "ok"); });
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
    con.printf("Wi-Fi \"%s\" ligado. Página: http://%s ou http://fielamigo.local (sinal %d dBm)\n",
                  WIFI_SSID, WiFi.localIP().toString().c_str(), WiFi.RSSI());
  else if (WiFi.getMode() == WIFI_AP)
    con.printf("Modo AP: liga-te à rede FielAmigo (pass: bacalhau) e abre http://%s\n",
                  WiFi.softAPIP().toString().c_str());
  else
    con.printf("Wi-Fi \"%s\" em baixo (a tentar religar).\n", WIFI_SSID);
}

void iniciarWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  con.print("Wi-Fi");
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) { delay(500); con.print('.'); }
  if (WiFi.status() == WL_CONNECTED) {
    configTzTime(FUSO_HORARIO, "pool.ntp.org");   // hora para o modo noite
    con.printf("\nLigado. Abre http://%s ou http://fielamigo.local\n", WiFi.localIP().toString().c_str());
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.softAP("FielAmigo", "bacalhau");
    con.printf("\nSem Wi-Fi. Liga-te à rede FielAmigo (pass: bacalhau) e abre http://%s\n",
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
    con.println("ERRO: ADS1115 não encontrado (SDA 21, SCL 22, VDD 3V3, ADDR GND).");
    ecra.setSegments(TXT_ERRO);
    digitalWrite(PIN_LED_VERM, HIGH);
    while (true) delay(1000);
  }
  ads.setGain(GAIN_ONE);                 // ±4,096 V
  ads.setDataRate(RATE_ADS1115_860SPS);

  iniciarWiFi();
  iniciarWeb();
  con.println(MODO_DEMO ? "MODO DEMO: 1 s = 1 min." : "1 leitura por minuto.");
  notificar("Ligado. Mete a sonda na água com o bacalhau.");
  mudarEstado(DEMOLHAR);
}

void executarComando(String cmd) {
  cmd.trim();
  if (cmd.length() == 0) return;
  con.println("> " + cmd);
  if (cmd == "cal") calibrar();
  else if (cmd == "troquei") pedidoTroca = true;
  else if (cmd == "reset") reiniciar();
  else if (cmd == "ip") mostrarIP();
  else if (cmd == "tg") {
    if (strlen(TG_TOKEN) == 0) con.println("Telegram desligado (TG_TOKEN vazio no config.h).");
    else notificar("Teste: o Telegram está a funcionar.");
  }
  else con.println("Comandos: cal, troquei, reset, ip, tg");
}

void loop() {
  web.handleClient();

  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    executarComando(cmd);
  }
  if (cmdPendente.length()) {
    String cmd = cmdPendente; cmdPendente = "";
    executarComando(cmd);
  }

  if (millis() - ultimaAmostra >= AMOSTRA_MS || ultimaAmostra == 0) {
    ultimaAmostra = millis();
    passo();
  } else if (!MODO_DEMO && millis() - ultimaVivo >= VIVO_MS) {
    ultimaVivo = millis();
    leituraAoVivo();
  }
}
