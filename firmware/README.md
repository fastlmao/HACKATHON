# Firmware — Fiel Amigo

## `wokwi/` — simulação (Fase 0, sem hardware)
Abrir https://wokwi.com → novo projeto **ESP32 (Arduino)** e colar:
- `sketch.ino` → separador `sketch.ino`
- `diagram.json` → separador `diagram.json`
- `libraries.txt` → separador *Library Manager* (TM1637)

Versão **sem troca automática** (âmbito mudado às 13:38 de 28/11): sem servos nem sensores de nível. O aparelho avisa quando trocar a água e quando está pronto; a troca é à mão e é detetada pela queda brusca do sal (ou pelo botão TROQUEI, opcional, no GPIO4).

**Como testar (1 s real = 1 min de demolha):**
1. Carrega ▶ e sobe o pot **SAL** (ex.: ~70 %). Deixa quieto.
2. Após ~35 s com o sal parado (a janela de decisão é de 30 min), aparece `[AVISO -> telemóvel] Hora de TROCAR a água`, o ecrã mostra **troC**, o LED vermelho pisca e o buzzer apita.
3. "Troca a água": baixa o pot SAL quase a 0 (ou carrega no botão TROQUEI). Começa o ciclo seguinte.
4. Sobe o pot menos do que antes (o bacalhau solta menos sal). A partir do 2.º ciclo aparece a previsão "Pronto em ~X h".
5. Quando um patamar fica abaixo de 1,0 g/L → **Pron** e LED verde.
6. Pot **TEMP** acima de 7 °C → alarme.

Simulado vs. real: pots = ADS1115 A0 (sal) e A3 (NTC); avisos no monitor série em vez de Telegram/web.

## `teste_sensor_sal/` — teste do sensor real (ESP32 + ADS1115, na bancada)
Ver comentários no topo do sketch. Não corre no Wokwi.

## `fiel_amigo/` — firmware real da sonda (ESP32 + ADS1115)
O produto: sonda na água (sal + temperatura), avisos de troca e de "pronto" no telemóvel. Mesma lógica da simulação (README, secção 9).
1. Bibliotecas: **Adafruit ADS1X15** e **TM1637** (Avishay Orpaz). O resto vem com o pacote ESP32.
2. Copiar `config.example.h` para `config.h` e preencher Wi-Fi (o hotspot do telemóvel serve) e Telegram (opcional). O `config.h` não vai para o GitHub.
3. Placa "ESP32 Dev Module", carregar, Monitor Série a 115200. Aparece o endereço da página (ou `http://fielamigo.local`). Sem Wi-Fi, o ESP32 cria a rede `FielAmigo` (pass `bacalhau`).
4. **Calibrar:** sonda em cada solução (0/1/2/5/10 g/L, todas já frias, 1 h no frigorífico), escrever `cal` no Monitor Série e copiar o K20 para `CAL_K` (os valores que lá estão são provisórios).
5. Para o pitch: `MODO_DEMO true` em `config.h` (1 s = 1 min).

Página web: estado, sal, temperatura, ciclo, "pronto em", gráfico ao vivo, botão "Troquei a água" e alvo (pouco sal / normal / mais salgado). Telegram: ligado, hora de trocar (+ lembrete de 10 em 10 min), troca detetada, pronto, acima de 7 °C. Comandos série: `cal`, `troquei`, `reset`.

Modo noite (23h–8h, só com Wi-Fi a sério e `MODO_DEMO false`): sem buzzer nem lembretes; às 22h30 avisa se a próxima troca cair de madrugada; às 8h lembra uma troca por fazer. Desliga-se com `MODO_NOITE = false`.
