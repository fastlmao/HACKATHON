// Copia este ficheiro para "config.h" (na mesma pasta) e preenche.
// O config.h não vai para o GitHub (está no .gitignore): tem passwords.
#pragma once

// Wi-Fi (ex.: hotspot do telemóvel). Se falhar, o ESP32 cria a rede "FielAmigo".
#define WIFI_SSID      "nome-da-rede"
#define WIFI_PASS      "password"

// Telegram: cria o bot no @BotFather (dá o TOKEN); manda uma mensagem ao bot e
// abre https://api.telegram.org/bot<TOKEN>/getUpdates para ver o teu chat id.
// Deixa vazio ("") para desligar o Telegram.
#define TG_TOKEN       ""
#define TG_CHAT_ID     ""

// Modo demo: 1 s real = 1 min (para o pitch). false = 1 leitura por minuto real.
#define MODO_DEMO      false
