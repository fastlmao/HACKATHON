# Firmware — Fiel Amigo

## `wokwi/` — simulação (Fase 0, sem hardware)
Abrir https://wokwi.com → novo projeto **ESP32 (Arduino)** e colar:
- `sketch.ino` → separador `sketch.ino`
- `diagram.json` → separador `diagram.json`
- `libraries.txt` → separador *Library Manager* (ESP32Servo e TM1637)

**Como testar (1 s real = 1 min de demolha):**
1. Arranca em ENCHER (3 s). Durante isso, sobe o pot **SAL** (ex.: ~70 %).
2. Em DEMOLHAR, deixa o pot quieto. Após 20 s, com dC/dt ≈ 0, dispara a troca: ESVAZIAR → ENCHER (os servos mexem).
3. Na nova água, baixa o pot SAL e sobe-o menos que antes (o bacalhau solta menos sal). Repete.
4. Quando um patamar fica abaixo de 1,0 g/L → **PRON** no ecrã e LED verde.
5. Pot **TEMP** acima de 7 °C → LED vermelho a piscar + buzzer.

Simulado vs. real: pots = ADS1115 A0 (sal) e A3 (NTC); níveis cheio/vazio simulados por tempo (real: ADS1115 A1/A2). Ângulos das válvulas (`ANG_ABERTO`/`ANG_FECHADO`) por confirmar com o cupão impresso.
