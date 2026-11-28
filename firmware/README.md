# Firmware — Fiel Amigo

## `wokwi/` — simulação (Fase 0, sem hardware)
Abrir https://wokwi.com → novo projeto **ESP32 (Arduino)** e colar:
- `sketch.ino` → separador `sketch.ino`
- `diagram.json` → separador `diagram.json`
- `libraries.txt` → separador *Library Manager* (TM1637)

Versão **sem troca automática** (âmbito mudado às 13:38 de 28/11): sem servos nem sensores de nível. O aparelho avisa quando trocar a água e quando está pronto; a troca é à mão e é detetada pela queda brusca do sal (ou pelo botão TROQUEI, opcional, no GPIO4).

**Como testar (1 s real = 1 min de demolha):**
1. Carrega ▶ e sobe o pot **SAL** (ex.: ~70 %). Deixa quieto.
2. Após ~20 s com o sal parado, aparece `[AVISO -> telemóvel] Hora de TROCAR a água`, o ecrã mostra **troC**, o LED vermelho pisca e o buzzer apita.
3. "Troca a água": baixa o pot SAL quase a 0 (ou carrega no botão TROQUEI). Começa o ciclo seguinte.
4. Sobe o pot menos do que antes (o bacalhau solta menos sal). A partir do 2.º ciclo aparece a previsão "Pronto em ~X h".
5. Quando um patamar fica abaixo de 1,0 g/L → **Pron** e LED verde.
6. Pot **TEMP** acima de 7 °C → alarme.

Simulado vs. real: pots = ADS1115 A0 (sal) e A3 (NTC); avisos no monitor série em vez de Telegram/web.

## `teste_sensor_sal/` — teste do sensor real (ESP32 + ADS1115, na bancada)
Ver comentários no topo do sketch. Não corre no Wokwi.
