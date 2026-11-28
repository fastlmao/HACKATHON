// =====================================================================
//  Fiel Amigo — SONDA v2 à prova de água (proposta, 28/11/2026)
//  OpenSCAD paramétrico. Unidades: mm. Material: PETG.
//
//  Conceito: "pinça de borda".
//   - CAIXA SECA por cima da borda da taça: ESP32 + ADS1115 numa placa
//     perfurada, tampa com junta, entrada do cabo USB-C por bucim.
//   - HASTE que desce por dentro da taça (canal para 4 fios) e um
//     GANCHO por fora: a borda fica entalada -> profundidade sempre igual.
//   - CABEÇA no fundo da haste: 2 parafusos M3 de INOX (A2/A4) a apontar
//     para baixo, com ALETA isolante entre eles, e o NTC encapsulado.
//     A cabeça é vazada com EPÓXI por cima (pelo canal) -> só o inox,
//     o epóxi e o NTC tocam na água.
//   - Linha de NÍVEL MÍNIMO gravada na haste.
//
//  Peças a imprimir (mudar PECA):  "caixa", "tampa", "pinca".
//  "montagem" e "explodido" são só para ver.
//
//  Tudo o que diz MEDIR é valor típico: confirmar com paquímetro.
//  ATENÇÃO: mudar a geometria dos elétrodos obriga a recalibrar (`cal`).
// =====================================================================

/* [O que mostrar] */
PECA = "montagem"; // [montagem, explodido, caixa, tampa, pinca, corte]

/* [Recipiente] */
BORDA_E    = 6;     // espessura da borda da taça/alguidar (MEDIR)
BORDA_FOLGA= 0.8;   // folga para encaixar à pressão
GANCHO_A   = 20;    // quanto o gancho desce por fora da borda
IMERSAO    = 55;    // da borda até à ponta dos parafusos (MEDIR: altura da água)

/* [Eletrónica] */
PLACA_C    = 70;    // placa perfurada 7×5 cm (MEDIR)
PLACA_L    = 50;    // (MEDIR)
COMP_A     = 20;    // altura máx. por cima da placa (ESP32 em barras fêmea) (MEDIR)
SOB_PLACA  = 4;     // espaço por baixo da placa (soldas)

/* [Caixa] */
PAREDE     = 2.4;   // 6 perímetros de 0,4 mm -> estanque a salpicos
FOLGA      = 1.0;   // folga placa-parede
RAIO       = 4;     // raio dos cantos
POSTE_D    = 7;     // postes dos parafusos da tampa
FURO_AUTO  = 2.6;   // M3 auto-roscante em PETG (ou 4,0 para inserto térmico)
JUNTA_D    = 2.0;   // cordão de silicone / O-ring Ø2 mm na ranhura da tampa
BUCIM_FURO = 15.5;  // PG9 (cabo 4–8 mm). O conector USB-C tem de passar no furo (MEDIR o teu cabo)
LED_D      = 5.2;   // furos para LED verde/vermelho na tampa (0 = sem furos)

/* [Haste e cabeça] */
HASTE_L    = 16;    // largura da haste (ao longo da borda)
HASTE_P    = 14;    // espessura da haste (= profundidade da cabeça: face plana para imprimir)
CANAL_D    = 6.5;   // canal dos fios (4 fios: SAL, COMUM, NTC×2)
CAB_C      = 44;    // comprimento da cabeça
CAB_A      = 16;    // altura da cabeça
CAB_PAREDE = 2.0;   // parede da cavidade de vazamento

/* [Elétrodos e NTC] */
ELET_DIST  = 15;    // distância entre eixos dos parafusos (geometria da célula!)
PARAF_D    = 3.3;   // furo M3
PORCA_S    = 5.7;   // M3 entre faces 5,5 + folga
PORCA_H    = 2.6;
PARAF_SAI  = 8;     // comprimento de inox exposto (M3×16 -> ~8 mm fora)
ALETA_E    = 2.0;   // espessura da aleta entre elétrodos
ALETA_SAI  = 11;    // aleta passa 3 mm além das pontas -> gota não faz ponte
NTC_D      = 5.2;   // NTC em tubo de inox Ø5 (MEDIR) ou gota de vidro em epóxi
NTC_SAI    = 10;    // quanto o NTC sai por baixo
NTC_AFAST  = 13;    // distância do NTC ao elétrodo mais próximo

/* [Marcação] */
NIVEL_ACIMA = 8;    // linha de nível mínimo: X mm acima do topo da cabeça

$fn = 48;
e = 0.01;
CAB_P = HASTE_P;    // cabeça com a mesma espessura da haste -> face da água plana

// ---------------- dimensões derivadas ----------------
INT_C = PLACA_C + 2*FOLGA + POSTE_D;   // espaço para os postes nos cantos
INT_L = PLACA_L + 2*FOLGA + POSTE_D;
INT_A = SOB_PLACA + 1.6 + COMP_A + 3;
EXT_C = INT_C + 2*PAREDE;
EXT_L = INT_L + 2*PAREDE;
EXT_A = INT_A + PAREDE;                 // caixa (fundo + paredes)
TAMPA_E = 3;

// Referências: z=0 = topo da borda; y=0 = meio da borda; água do lado y<0
Y_HASTE = -BORDA_E/2 - BORDA_FOLGA/2 - HASTE_P/2;   // eixo da haste
Y_GANCHO = BORDA_E/2 + BORDA_FOLGA/2 + PAREDE/2;
Z_CAB_TOPO = -IMERSAO + PARAF_SAI + CAB_A;

X_E1 = -ELET_DIST/2 - (NTC_AFAST + NTC_D/2)/2;     // elétrodos à esquerda
X_E2 = X_E1 + ELET_DIST;
X_ALETA = (X_E1 + X_E2)/2;
X_NTC = X_E2 + NTC_AFAST;

module rcube(s, r) {  // cubo de cantos arredondados (só em XY)
    hull() for (x = [r, s[0] - r], y = [r, s[1] - r]) translate([x, y, 0]) cylinder(r = r, h = s[2]);
}

// =====================================================================
// CAIXA SECA — fundo + paredes; assenta na flange da pinça
// =====================================================================
module caixa() {
    difference() {
        translate([-EXT_C/2, -EXT_L/2, 0]) rcube([EXT_C, EXT_L, EXT_A], RAIO);
        translate([-INT_C/2, -INT_L/2, PAREDE]) rcube([INT_C, INT_L, EXT_A], RAIO - PAREDE/2);
        // passagem dos fios da sonda (do canal da haste)
        translate([0, Y_HASTE, -e]) cylinder(d = CANAL_D, h = PAREDE + 2*e);
        // furos de fixação à flange da pinça (M3)
        for (x = [-1, 1]) translate([x*FLANGE_C/2 - x*5, Y_HASTE + 3, -e]) cylinder(d = 3.3, h = PAREDE + 2*e);
        // bucim PG9 para o cabo USB-C, na parede de FORA (y>0), longe da água
        translate([-EXT_C/2 + 18, EXT_L/2 - PAREDE - e, PAREDE + SOB_PLACA + 8])
            rotate([-90, 0, 0]) cylinder(d = BUCIM_FURO, h = PAREDE + 2*e);
    }
    // postes para os parafusos da tampa
    for (x = [-1, 1], y = [-1, 1])
        translate([x*(INT_C/2 - POSTE_D/2 + 0.6), y*(INT_L/2 - POSTE_D/2 + 0.6), 0]) difference() {
            cylinder(d = POSTE_D, h = EXT_A);
            translate([0, 0, PAREDE]) cylinder(d = FURO_AUTO, h = EXT_A);
        }
    // apoios da placa perfurada (a placa fica pousada, presa com 2 gotas de cola quente)
    for (x = [-1, 1], y = [-1, 1])
        translate([x*(PLACA_C/2 - 6), y*(PLACA_L/2 - 6), PAREDE - e]) cylinder(d = 5, h = SOB_PLACA);
}

// =====================================================================
// TAMPA — encaixe interior + ranhura para junta Ø2 mm, 4 parafusos M3
// =====================================================================
module tampa() {
    difference() {
        union() {
            translate([-EXT_C/2, -EXT_L/2, 0]) rcube([EXT_C, EXT_L, TAMPA_E], RAIO);
            // ressalto que entra na caixa (centra a tampa e protege a junta)
            translate([-INT_C/2 + 0.3, -INT_L/2 + 0.3, -3]) difference() {
                rcube([INT_C - 0.6, INT_L - 0.6, 3], RAIO - PAREDE/2);
                translate([1.6, 1.6, -e]) rcube([INT_C - 3.8, INT_L - 3.8, 3 + 2*e], 1);
            }
        }
        // ranhura da junta (por cima da parede da caixa)
        translate([0, 0, -e]) difference() {
            translate([-EXT_C/2 + PAREDE/2 - JUNTA_D/2 + 0.6, -EXT_L/2 + PAREDE/2 - JUNTA_D/2 + 0.6, 0])
                rcube([EXT_C - PAREDE - 1.2 + JUNTA_D, EXT_L - PAREDE - 1.2 + JUNTA_D, JUNTA_D*0.75], RAIO);
            translate([-EXT_C/2 + PAREDE/2 + JUNTA_D/2 + 0.6, -EXT_L/2 + PAREDE/2 + JUNTA_D/2 + 0.6, -e])
                rcube([EXT_C - PAREDE - 1.2 - JUNTA_D, EXT_L - PAREDE - 1.2 - JUNTA_D, JUNTA_D], RAIO - 1);
        }
        // parafusos M3 (cabeça escareada por cima)
        for (x = [-1, 1], y = [-1, 1])
            translate([x*(INT_C/2 - POSTE_D/2 + 0.6), y*(INT_L/2 - POSTE_D/2 + 0.6), -5]) {
                cylinder(d = 3.4, h = 10);
                translate([0, 0, 5 + TAMPA_E - 1.7]) cylinder(d1 = 3.4, d2 = 6.4, h = 1.71);
            }
        // LEDs (verde = pronto, vermelho = trocar). Colar por dentro com cola quente.
        if (LED_D > 0) for (k = [-1, 1]) translate([k*8, EXT_L/2 - 12, -5]) cylinder(d = LED_D, h = 10);
        // gravação
        translate([0, -6, TAMPA_E - 0.6]) linear_extrude(1)
            text("FIEL AMIGO", size = 7, halign = "center", valign = "center", font = "Liberation Sans:style=Bold");
    }
}

// =====================================================================
// PINÇA — flange + haste + gancho + cabeça dos elétrodos (uma só peça)
// Imprimir deitada com a face do lado da água (y mín.) na mesa, 100 % de enchimento
// na cabeça e na haste (ou ≥ 6 perímetros), PETG.
// =====================================================================
FLANGE_C = max(HASTE_L, CAB_C) + 0;  // largura da flange
FLANGE_P = BORDA_E + BORDA_FOLGA + HASTE_P + PAREDE;
FLANGE_E = 3;

module pinca() {
    difference() {
        union() {
            // flange (fica entre a borda e o fundo da caixa)
            translate([-FLANGE_C/2, Y_HASTE - HASTE_P/2, 0]) cube([FLANGE_C, FLANGE_P, FLANGE_E]);
            // haste (dentro da taça)
            translate([-HASTE_L/2, Y_HASTE - HASTE_P/2, Z_CAB_TOPO - e]) cube([HASTE_L, HASTE_P, -Z_CAB_TOPO + FLANGE_E]);
            // gancho (por fora da taça)
            translate([-HASTE_L/2, Y_GANCHO - PAREDE/2, -GANCHO_A]) cube([HASTE_L, PAREDE, GANCHO_A + e]);
            // cabeça
            translate([-CAB_C/2, Y_HASTE - CAB_P/2, Z_CAB_TOPO - CAB_A]) cube([CAB_C, CAB_P, CAB_A]);
            // aleta isolante entre os elétrodos
            translate([X_ALETA - ALETA_E/2, Y_HASTE - CAB_P/2, Z_CAB_TOPO - CAB_A - ALETA_SAI])
                cube([ALETA_E, CAB_P, ALETA_SAI + e]);
        }
        // canal dos fios (da flange até à cavidade da cabeça)
        translate([0, Y_HASTE, Z_CAB_TOPO - CAB_A + CAB_PAREDE + 2]) cylinder(d = CANAL_D, h = -Z_CAB_TOPO + CAB_A + 10);
        // cavidade de vazamento (epóxi) dentro da cabeça
        translate([-CAB_C/2 + CAB_PAREDE, Y_HASTE - CAB_P/2 + CAB_PAREDE, Z_CAB_TOPO - CAB_A + CAB_PAREDE + 2])
            cube([CAB_C - 2*CAB_PAREDE, CAB_P - 2*CAB_PAREDE, CAB_A - 2*CAB_PAREDE - 2]);
        // parafusos de inox + porca cativa (a porca prende o terminal de olhal do fio)
        for (x = [X_E1, X_E2]) translate([x, Y_HASTE, Z_CAB_TOPO - CAB_A - e]) {
            cylinder(d = PARAF_D, h = CAB_A);
            translate([0, 0, CAB_PAREDE + 2 - PORCA_H + e]) cylinder(d = PORCA_S/cos(30), h = PORCA_H + e, $fn = 6);
        }
        // NTC (tubo de inox ou gota em epóxi), atravessa o fundo da cabeça
        translate([X_NTC, Y_HASTE, Z_CAB_TOPO - CAB_A - e]) cylinder(d = NTC_D, h = CAB_A);
        // fixação à caixa (M3, porca por baixo da flange)
        for (x = [-1, 1]) translate([x*FLANGE_C/2 - x*5, Y_HASTE + 3, -e]) cylinder(d = 3.3, h = FLANGE_E + 2*e);
        // LINHA DE NÍVEL MÍNIMO gravada (as 4 faces) + texto
        translate([0, Y_HASTE, Z_CAB_TOPO + NIVEL_ACIMA]) difference() {
            cube([HASTE_L + 2, HASTE_P + 2, 0.8], center = true);
            cube([HASTE_L - 1.2, HASTE_P - 1.2, 1], center = true);
        }
        translate([0, Y_HASTE - HASTE_P/2 + 0.6, Z_CAB_TOPO + NIVEL_ACIMA + 2.5]) rotate([90, 0, 0])
            linear_extrude(1) text("MIN", size = 4, halign = "center", font = "Liberation Sans:style=Bold");
    }
}

// =====================================================================
// Peças compradas (só para ver)
// =====================================================================
module parafusos_e_ntc() {
    for (x = [X_E1, X_E2]) translate([x, Y_HASTE, Z_CAB_TOPO - CAB_A - PARAF_SAI]) {
        color("silver") cylinder(d = 3, h = PARAF_SAI + CAB_PAREDE + 2 + 3);
        color("silver") translate([0, 0, PARAF_SAI + CAB_PAREDE + 2]) cylinder(d = 5.5/cos(30), h = 2.4, $fn = 6);
        color("silver") translate([0, 0, -2]) cylinder(d = 5.5, h = 2);   // cabeça do parafuso
    }
    color("#bbb") translate([X_NTC, Y_HASTE, Z_CAB_TOPO - CAB_A - NTC_SAI]) cylinder(d = 5, h = NTC_SAI + CAB_A - 2);
}
module epoxi() {   // enchimento da cavidade e do canal até ~10 mm acima do nível
    color("#e8c547", 0.8) intersection() {
        union() {
            translate([-CAB_C/2 + CAB_PAREDE, Y_HASTE - CAB_P/2 + CAB_PAREDE, Z_CAB_TOPO - CAB_A + CAB_PAREDE + 2])
                cube([CAB_C - 2*CAB_PAREDE, CAB_P - 2*CAB_PAREDE, CAB_A - 2*CAB_PAREDE - 2]);
            translate([0, Y_HASTE, Z_CAB_TOPO - 3]) cylinder(d = CANAL_D, h = NIVEL_ACIMA + 13);
        }
        translate([-100, -100, -500]) cube([200, 200, 500 + Z_CAB_TOPO + NIVEL_ACIMA + 10]);
    }
}
module eletronica() {
    translate([-PLACA_C/2, -PLACA_L/2, PAREDE + SOB_PLACA]) {
        color("#c8a165") cube([PLACA_C, PLACA_L, 1.6]);                          // placa perfurada
        color("#111") translate([3, 3, 9]) cube([51.5, 28.3, 1.6]);              // ESP32
        color("silver") translate([3 + 51.5 - 25.5 + 1, 3 + 6, 10.6]) cube([17, 16, 2.4]);
        color("#222") for (y = [3.5, 3 + 28.3 - 2.5]) translate([3, y, 1.6]) cube([48.3, 2.5, 7.4]); // barras fêmea
        color("#1a1a40") translate([PLACA_C - 30, PLACA_L - 20, 4]) cube([28, 17.6, 1.6]);   // ADS1115
    }
}
module taca_corte() {  // borda da taça, para referência
    color("white", 0.3) translate([-60, -BORDA_E/2, -IMERSAO - 25]) cube([120, BORDA_E, IMERSAO + 25]);
    color("#7bc", 0.3) translate([-60, -BORDA_E/2 - 70, -IMERSAO - 25]) cube([120, 70, IMERSAO + 25 + Z_CAB_TOPO + NIVEL_ACIMA + 5]);
}

// =====================================================================
module montagem(dz = 0) {
    color("#2f7d6d") pinca();
    parafusos_e_ntc();
    epoxi();
    translate([0, 0, FLANGE_E + dz]) {
        color("#e7e3d8") caixa();
        translate([0, 0, dz]) eletronica();
        translate([0, 0, EXT_A + 3*dz]) color("#2f7d6d") tampa();
    }
}

if (PECA == "montagem")  { montagem(); taca_corte(); }
if (PECA == "explodido") montagem(25);
module fatia() translate([-200, Y_HASTE, -300]) cube([400, 60, 600]);
if (PECA == "corte") {  // corte pelo eixo da haste, visto do lado da água
    color("#2f7d6d") render() intersection() { pinca(); fatia(); }
    color("silver") render() intersection() { parafusos_e_ntc(); fatia(); }
    color("#e8c547") render() intersection() { epoxi(); fatia(); }
    translate([0, 0, FLANGE_E]) {
        color("#e7e3d8") render() intersection() { caixa(); translate([0, 0, -FLANGE_E]) fatia(); }
        color("#333") render() intersection() { eletronica(); translate([0, 0, -FLANGE_E]) fatia(); }
        translate([0, 0, EXT_A]) color("#2f7d6d") render() intersection() { tampa(); translate([0, 0, -FLANGE_E - EXT_A]) fatia(); }
    }
    color("#ddd") translate([-60, -BORDA_E/2, -IMERSAO - 25]) cube([120, BORDA_E, IMERSAO + 25]);  // borda da taça
}
if (PECA == "caixa")     caixa();
if (PECA == "tampa")     translate([0, 0, TAMPA_E]) rotate([180, 0, 0]) tampa();
if (PECA == "pinca")     translate([0, 0, -(Y_HASTE - HASTE_P/2)]) rotate([90, 0, 0]) pinca(); // deitada
