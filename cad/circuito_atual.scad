// =====================================================================
//  Fiel Amigo — circuito ATUAL (protótipo de breadboard, 28/11/2026)
//  Modelo de visualização (não é para imprimir). Unidades: mm.
//
//  O que está aqui:
//   - breadboard grande (830 pontos) + breadboard pequena (400 pontos)
//   - ESP32 NodeMCU USB-C (38 pinos) a atravessar as duas breadboards
//   - módulo ADS1115 (I2C: SDA GPIO21, SCL GPIO22, 3V3, ADDR->GND)
//   - resistência 1 kΩ: GPIO25 -> nó A0 (= elétrodo SAL)
//   - sonda atual: 2 pinos de jumper (SAL no nó A0, COMUM no GPIO26)
//     presos num estabilizador de plástico com cola quente
//   - NTC 10k em A3: AINDA NÃO LIGADO (mostrado a cinzento, opcional)
//
//  As medidas marcadas "MEDIR" são valores típicos de catálogo:
//  confirmar com paquímetro antes de usar para alguma coisa física.
//  As posições dos fios são aproximadas (lidas da foto das 21:36).
// =====================================================================

/* [Breadboards] */
BB_C      = 165.1;  // comprimento da breadboard 830 pontos (MEDIR)
BB_L      = 54.6;   // largura (MEDIR)
BB_A      = 8.5;    // altura (MEDIR)
BBP_C     = 82.6;   // comprimento da breadboard 400 pontos (MEDIR)
PASSO     = 2.54;   // passo dos furos (norma 0,1")

/* [ESP32 NodeMCU-32S USB-C, 38 pinos] */
ESP_C     = 51.5;   // comprimento da PCB (MEDIR)
ESP_L     = 28.3;   // largura da PCB (MEDIR)
ESP_E     = 1.6;    // espessura da PCB
ESP_FILAS = 25.4;   // distância entre as duas filas de pinos (MEDIR: 22,86 ou 25,4)
ESP_ALT   = 9.0;    // altura da PCB acima da breadboard (pinos macho)

/* [ADS1115 (módulo azul/preto 10 pinos)] */
ADS_C     = 28.0;   // (MEDIR)
ADS_L     = 17.6;   // (MEDIR)

/* [Sonda atual] */
SONDA_GAP = 15;     // distância entre as pontas SAL e COMUM (MEDIR — "~1,5 cm")
SONDA_POS = [0, 175, 4]; // onde está a sonda (dentro da taça), relativo à breadboard
TACA_D    = 150;    // diâmetro da taça (MEDIR)
TACA_A    = 70;     // altura da taça (MEDIR)
MOSTRAR_TACA = true;
MOSTRAR_NTC  = true; // NTC ainda não ligado: aparece a cinzento

$fn = 24;

// ---------------------------------------------------------------------
// Breadboard genérica: corpo, calha central e furos (só os de cima, como
// pequenos quadrados escuros, para ler a orientação)
module breadboard(c, l, a) {
    difference() {
        color("white") cube([c, l, a]);
        // calha central (separa as metades a–e / f–j)
        translate([-1, l/2 - 1.5, a - 2]) cube([c + 2, 3, 3]);
    }
    // furos (desenho simplificado)
    n = floor((c - 6) / PASSO);
    for (i = [0:n-1]) for (j = [0:4]) {
        color("#333") translate([3 + i*PASSO, l/2 + 3.5 + j*PASSO, a - 0.2]) cube([1, 1, 0.3]);
        color("#333") translate([3 + i*PASSO, l/2 - 4.5 - j*PASSO, a - 0.2]) cube([1, 1, 0.3]);
    }
    // carris de alimentação (linha vermelha +, azul −)
    for (s = [0, 1]) {
        y0 = s == 0 ? 2 : l - 7;
        color("red")  translate([3, y0 + 4.4, a - 0.1]) cube([c - 6, 0.5, 0.2]);
        color("blue") translate([3, y0,       a - 0.1]) cube([c - 6, 0.5, 0.2]);
    }
}

// ESP32 NodeMCU: PCB preta, módulo WROOM com blindagem, USB-C, LED vermelho
module esp32() {
    color("#111") cube([ESP_C, ESP_L, ESP_E]);
    // módulo ESP-WROOM-32 (18 × 25,5 mm; blindagem metálica)
    color("#222") translate([ESP_C - 25.5, (ESP_L - 18)/2, ESP_E]) cube([25.5, 18, 0.8]);
    color("silver") translate([ESP_C - 25.5 + 1, (ESP_L - 16)/2, ESP_E + 0.8]) cube([17, 16, 2.4]);
    // USB-C na ponta oposta à antena
    color("silver") translate([-1.2, ESP_L/2 - 4.5, ESP_E]) cube([7.5, 9, 3.2]);
    // botões EN / BOOT
    for (y = [3, ESP_L - 7]) color("#ccc") translate([2, y, ESP_E]) cube([4, 4, 1.5]);
    // LED de alimentação
    color("red") translate([12, ESP_L - 6, ESP_E]) cube([1.6, 0.8, 0.6]);
    // pinos macho (19 por lado)
    for (k = [0:18]) for (y = [(ESP_L - ESP_FILAS)/2, (ESP_L + ESP_FILAS)/2])
        color("gold") translate([3 + k*PASSO, y, -ESP_ALT + ESP_E]) cylinder(d = 0.64, h = ESP_ALT, $fn = 4);
}

// Módulo ADS1115 com 10 pinos numa fila
module ads1115() {
    color("#1a1a40") cube([ADS_C, ADS_L, 1.6]);
    color("#111") translate([ADS_C/2 - 2.5, ADS_L/2 - 2, 1.6]) cube([5, 4, 1]);   // chip MSOP-10
    for (k = [0:9]) color("gold") translate([1.5 + k*PASSO, 1.5, -2.5]) cylinder(d = 0.9, h = 4.5, $fn = 6);
}

// Resistência axial (1 kΩ: castanho-preto-vermelho)
module resistencia(p1, p2) {
    meio = (p1 + p2)/2;
    v = p2 - p1; ang = atan2(v[1], v[0]);
    color("silver") fio_reto(p1, p2, 0.5);
    translate(meio + [0, 0, 2]) rotate([0, 90, ang]) {
        color("#d8c7a0") cylinder(d = 2.3, h = 6.3, center = true);
        for (k = [0:2]) color(["#6b3a1f", "black", "red"][k])
            translate([0, 0, -2 + k*1.3]) cylinder(d = 2.4, h = 0.5, center = true);
    }
}

// Fios: curva em arco entre dois pontos (hull de esferas ao longo da curva)
module fio_reto(a, b, d) { hull() { translate(a) sphere(d = d, $fn = 8); translate(b) sphere(d = d, $fn = 8); } }
module fio(a, b, cor, alt = 15, d = 1.4) {
    N = 14;
    pts = [for (i = [0:N]) let(t = i/N) a + (b - a)*t + [0, 0, alt*4*t*(1 - t)]];
    color(cor) for (i = [0:N-1]) fio_reto(pts[i], pts[i + 1], d);
}

// Sonda atual: dois pinos de jumper macho colados num estabilizador
module sonda_atual() {
    color("#ddd") translate([-SONDA_GAP/2 - 3, -2, 0]) cube([SONDA_GAP + 6, 4, 12]);       // estabilizador (MEDIR)
    color("#f5f5dc", 0.7) translate([-SONDA_GAP/2 - 4, -3, 4]) cube([SONDA_GAP + 8, 6, 6]); // cola quente
    for (x = [-SONDA_GAP/2, SONDA_GAP/2]) {
        color("#111") translate([x - 1.25, -1.25, 0]) cube([2.5, 2.5, 14]);  // corpo Dupont
        color("gold") translate([x, 0, -6]) cylinder(d = 0.64, h = 6, $fn = 4); // ponta = elétrodo
    }
}

module taca() {
    color("white", 0.25) difference() {
        cylinder(d1 = TACA_D*0.55, d2 = TACA_D, h = TACA_A, $fn = 64);
        translate([0, 0, 4]) cylinder(d1 = TACA_D*0.55 - 6, d2 = TACA_D - 6, h = TACA_A, $fn = 64);
    }
    color("#9cd", 0.35) translate([0, 0, 4]) cylinder(d1 = TACA_D*0.55 - 6, d2 = TACA_D*0.85, h = TACA_A*0.6, $fn = 64);
}

// ---------------------------------------------------------------------
// Montagem (origem = canto da breadboard grande)
breadboard(BB_C, BB_L, BB_A);
translate([0, -BB_L - 1, 0]) breadboard(BBP_C, BB_L, BB_A);

// ESP32 a atravessar as duas breadboards (uma fila de pinos em cada)
ESP_POS = [8, -ESP_L/2 - 0.5, BB_A + ESP_ALT - ESP_E];
translate(ESP_POS) esp32();

// ADS1115 na ponta oposta da breadboard grande
ADS_POS = [BB_C - 40, BB_L/2 + 4, BB_A + 3];
translate(ADS_POS) ads1115();

// Coordenadas úteis (topo da breadboard)
function furo(i, lado) = [3.5 + i*PASSO, lado > 0 ? BB_L/2 + 4 + 2*PASSO : BB_L/2 - 4 - 2*PASSO, BB_A];
P_GPIO25 = ESP_POS + [3 + 9*PASSO, ESP_L, -ESP_ALT + ESP_E] + [0, 2, ESP_ALT];
P_GPIO26 = ESP_POS + [3 + 10*PASSO, ESP_L, 0] + [0, 2, 0];
P_3V3    = ESP_POS + [3, ESP_L, 0] + [0, 2, 0];
P_GND    = ESP_POS + [3 + 18*PASSO, ESP_L, 0] + [0, 2, 0];
P_SDA    = ESP_POS + [3 + 5*PASSO, 0, 0] + [0, -2, 0];
P_SCL    = ESP_POS + [3 + 2*PASSO, 0, 0] + [0, -2, 0];
NO_A0    = furo(30, -1);   // nó A0 / elétrodo SAL
NO_COMUM = furo(33, -1);   // elétrodo COMUM
ADS_PIN  = function(k) ADS_POS + [1.5 + k*PASSO, 1.5, 2];  // VDD,GND,SCL,SDA,ADDR,ALRT,A0..A3

// R1 1 kΩ: GPIO25 -> nó A0
resistencia(furo(26, -1), NO_A0);
// Fios (cores como na foto)
fio(P_3V3,    ADS_PIN(0), "red",    25);
fio(P_GND,    ADS_PIN(1), "blue",   18);
fio(P_SCL,    ADS_PIN(2), "orange", 35);
fio(P_SDA,    ADS_PIN(3), "yellow", 30);
fio(ADS_PIN(1) + [0,0,0], ADS_PIN(4), "#8b6b4a", 6);   // ADDR -> GND
fio(P_GPIO25, furo(26, -1), "#d33", 12);
fio(NO_A0,    ADS_PIN(6), "#8b6b4a", 14);              // nó A0 -> ADS A0
fio(P_GPIO26, NO_COMUM, "#d33", 12);

// Cabos para a sonda dentro da taça (verde = SAL, branco = COMUM)
translate(SONDA_POS + [0, 0, 20]) sonda_atual();
fio(NO_A0 + [0, 0, 2],    SONDA_POS + [-SONDA_GAP/2, 0, 34], "green", 60, 1.6);
fio(NO_COMUM + [0, 0, 2], SONDA_POS + [ SONDA_GAP/2, 0, 34], "white", 55, 1.6);
if (MOSTRAR_TACA) translate(SONDA_POS + [0, 0, -4]) taca();

// NTC 10k em A3 (ainda não ligado): divisor 3V3 — 10k — A3 — NTC — GND
if (MOSTRAR_NTC) {
    translate(furo(45, 1)) color("#888") resistencia([0, 0, 0], [5*PASSO, 0, 0]);
    translate(furo(52, 1) + [0, 0, 3]) color("#555") sphere(d = 3);          // gota NTC
    fio(ADS_PIN(9), furo(50, 1), "#888", 10);
}
