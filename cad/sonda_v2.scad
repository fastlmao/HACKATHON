// =====================================================================
//  Fiel Amigo — SONDA v2 à prova de água (rev. 29/11/2026, issue #13)
//  OpenSCAD paramétrico. Unidades: mm. Material: PETG.
//
//  Conceito: "pinça de borda".
//   - CAIXA SECA por cima da borda da taça: ESP32 + ADS1115 numa placa
//     perfurada, tampa com junta, entrada do cabo USB-C por bucim.
//   - HASTE que desce por dentro da taça (canal para 4 fios) e um
//     GANCHO por fora: a borda fica entalada -> profundidade sempre igual.
//   - CABEÇA no fundo da haste: 2 parafusos de INOX a apontar para baixo
//     (M8×30 A2, os que temos; ou M3×16 se aparecerem: mudar ELETRODO),
//     ALETA isolante entre eles e o NTC encapsulado.
//     A cabeça tem uma JANELA do lado da parede da taça: mete-se a porca e
//     o olhal, aperta-se com a chave, tapa-se com fita e enche-se por lá
//     com COLA QUENTE -> só inox, cola e NTC tocam na água.
//   - Linha de NÍVEL MÍNIMO gravada na haste.
//
//  Peças a imprimir (mudar PECA):  "caixa", "tampa", "pinca".
//  "montagem" e "explodido" são só para ver.
//
//  Tudo o que diz MEDIR é valor típico: confirmar (paquímetro ou régua).
//  ATENÇÃO: mudar a geometria dos elétrodos obriga a recalibrar (`cal`).
// =====================================================================

/* [O que mostrar] */
PECA = "montagem"; // [montagem, explodido, caixa, tampa, pinca, corte]

/* [Elétrodos] */
ELETRODO = "M8";   // [M8, M3]  M8×30 inox A2 (comprados 28/11) ou M3×16 inox

/* [Recipiente] */
BORDA_E    = 6;     // espessura da borda da taça/alguidar (MEDIR)
BORDA_FOLGA= 0.8;   // folga para encaixar à pressão
GANCHO_A   = 20;    // quanto o gancho desce por fora da borda
IMERSAO    = 70;    // da borda até à ponta dos parafusos (MEDIR: altura da água)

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
HASTE_P_MIN= 14;    // espessura mínima da haste (cresce se a porca não couber)
CANAL_D    = 6.5;   // canal dos fios (4 fios: SAL, COMUM, NTC×2)
CAB_PAREDE = 2.0;   // paredes da cavidade
CAV_FOLGA  = 5;     // altura livre na cavidade por cima da porca (fios + enchimento)
TERMINAL_E = 1.0;   // espessura do terminal de olhal (ou anilha + fio)
JANELA     = true;  // janela na face do lado da parede da taça: meter porcas/olhais e encher
/* [Vedação com cola quente] */
LABIO      = 1.5;   // a janela é mais pequena que a cavidade: o bloco de cola fica preso (não sai)
REBAIXO    = 1.2;   // rebaixo à volta da janela, para a última camada de cola (ou tampinha) assentar
REBAIXO_L  = 2.5;   // largura do rebaixo
ANEL_COLA  = 1.5;   // rebaixo por fora à volta de cada parafuso e do NTC: leva cola = junta

/* [NTC] */
NTC_D      = 4.0;   // gota NTC 10k + termoretrátil (MEDIR); 5,2 se for tubo de inox Ø5
NTC_SAI    = 5;     // quanto o NTC sai por baixo
NTC_AFAST  = 13;    // distância do NTC à cabeça do parafuso mais próxima

/* [Marcação] */
NIVEL_ACIMA = 8;    // linha de nível mínimo: X mm acima do topo da cabeça

$fn = 48;
e = 0.01;

// ---------------- tabela de parafusos (valores ISO; MEDIR os teus) ----------------
//            furo  porca(faces) porca_h  cabeça(Ø cantos) cabeça_h  comp  dist_eixos  fundo
M3 = [        3.3,  5.7,         2.6,     5.6,             3.0,      16,   15,         3   ];
M8 = [        8.5,  13.3,        6.8,     15.0,            5.5,      30,   22,         5   ];
P = ELETRODO == "M3" ? M3 : M8;
PARAF_D   = P[0];
PORCA_S   = P[1];             // entre faces (+ folga)
PORCA_H   = P[2];
PCAB_D    = P[3];             // cabeça do parafuso, entre cantos (M8 sextavado 13 mm)
PCAB_H    = P[4];
PARAF_L   = P[5];             // comprimento sob a cabeça
ELET_DIST = P[6];             // distância entre eixos -> geometria da célula! (recalibrar)
FUNDO     = P[7];             // espessura do fundo da cabeça (o parafuso atravessa-o)
PORCA_DC  = PORCA_S/cos(30);  // porca entre cantos

// Sem porca cativa (só há 1 porca por parafuso, issue #14): fundo -> olhal -> porca,
// apertada com a chave pela janela. O resto do parafuso fica na água.
PARAF_SAI = PARAF_L - FUNDO - TERMINAL_E - PORCA_H - 1;   // 1 mm de rosca acima da porca
CAV_A     = TERMINAL_E + PORCA_H + 1 + CAV_FOLGA;
CAB_A     = FUNDO + CAV_A + CAB_PAREDE;
HASTE_P   = max(HASTE_P_MIN, PORCA_DC + 2*CAB_PAREDE + 1);
CAB_P     = HASTE_P;                          // face da água plana (imprime deitada)
SALIENCIA = PARAF_SAI + PCAB_H;               // quanto o elétrodo sai por baixo
ALETA_E   = 2.0;
ALETA_SAI = SALIENCIA + 3;                    // aleta passa 3 mm além das pontas

// posições em X (cabeça centrada na haste)
_x0   = -PORCA_DC/2 - CAB_PAREDE - 1;         // borda esquerda, relativa ao elétrodo 1
_x1   = ELET_DIST + PCAB_D/2 + NTC_AFAST + NTC_D/2 + CAB_PAREDE + 1;
CAB_C = _x1 - _x0;
X_E1  = -CAB_C/2 - _x0;
X_E2  = X_E1 + ELET_DIST;
X_ALETA = (X_E1 + X_E2)/2;
X_NTC = X_E2 + PCAB_D/2 + NTC_AFAST;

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
Z_CAB_TOPO = -IMERSAO + SALIENCIA + CAB_A;
Z_CAV = Z_CAB_TOPO - CAB_A + FUNDO;                  // chão da cavidade

echo(str("Sonda ", ELETRODO, ": cabeça ", CAB_C, " × ", CAB_P, " × ", CAB_A,
         " mm, eixos a ", ELET_DIST, " mm, elétrodo sai ", SALIENCIA, " mm"));
assert(Z_CAB_TOPO + NIVEL_ACIMA < -5, "IMERSAO pequena demais para esta cabeça: aumentar IMERSAO");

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
        for (f = FLANGE_FUROS) translate([f[0], f[1], -e]) cylinder(d = 3.3, h = PAREDE + 2*e);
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
FLANGE_E = 5;   // mais grossa: o cabo USB-C puxa a caixa (issue #14)
FLANGE_FUROS = [for (x = [-1, 1], y = [0, 1]) [x*(HASTE_L/2 + 8), y == 0 ? Y_HASTE - HASTE_P/2 + 4 : Y_GANCHO + PAREDE/2 - 4]];

module pinca() {
    difference() {
        union() {
            // flange (fica entre a borda e o fundo da caixa)
            translate([-FLANGE_C/2, Y_HASTE - HASTE_P/2, 0]) cube([FLANGE_C, FLANGE_P, FLANGE_E]);
            // haste (dentro da taça)
            translate([-HASTE_L/2, Y_HASTE - HASTE_P/2, Z_CAB_TOPO - e]) cube([HASTE_L, HASTE_P, -Z_CAB_TOPO + FLANGE_E]);
            // nervuras entre a flange e a haste (do lado da água, ficam na mesa ao imprimir)
            for (sx = [-1, 1]) hull() {
                translate([sx > 0 ? HASTE_L/2 - e : -FLANGE_C/2, Y_HASTE - HASTE_P/2, -e])
                    cube([FLANGE_C/2 - HASTE_L/2 + e, 3, e]);
                translate([sx > 0 ? HASTE_L/2 - e : -HASTE_L/2 - e, Y_HASTE - HASTE_P/2, -20]) cube([2*e, 3, 20]);
            }
            // gancho (por fora da taça)
            translate([-HASTE_L/2, Y_GANCHO - PAREDE/2, -GANCHO_A]) cube([HASTE_L, PAREDE, GANCHO_A + e]);
            // cabeça
            translate([-CAB_C/2, Y_HASTE - CAB_P/2, Z_CAB_TOPO - CAB_A]) cube([CAB_C, CAB_P, CAB_A]);
            // aleta isolante entre os elétrodos
            translate([X_ALETA - ALETA_E/2, Y_HASTE - CAB_P/2, Z_CAB_TOPO - CAB_A - ALETA_SAI])
                cube([ALETA_E, CAB_P, ALETA_SAI + e]);
        }
        // canal dos fios (da flange até à cavidade da cabeça)
        translate([0, Y_HASTE, Z_CAV]) cylinder(d = CANAL_D, h = -Z_CAV + 10);
        // cavidade de enchimento dentro da cabeça
        translate([-CAB_C/2 + CAB_PAREDE, Y_HASTE - CAB_P/2 + CAB_PAREDE, Z_CAV])
            cube([CAB_C - 2*CAB_PAREDE, CAB_P - 2*CAB_PAREDE, CAV_A]);
        // JANELA na face do lado da parede da taça (y máx.): entra a porca, o olhal e a
        // chave; depois tapa-se com fita, deita-se a sonda e enche-se por aqui (issue #14)
        if (JANELA) {
            // abertura (menor que a cavidade em LABIO: a cola fica presa por dentro)
            translate([-CAB_C/2 + CAB_PAREDE + LABIO, Y_HASTE, Z_CAV + LABIO])
                cube([CAB_C - 2*CAB_PAREDE - 2*LABIO, CAB_P/2 + 1, CAV_A - 2*LABIO]);
            // rebaixo exterior à volta da janela
            translate([-CAB_C/2 + CAB_PAREDE + LABIO - REBAIXO_L, Y_HASTE + CAB_P/2 - REBAIXO, Z_CAV + LABIO - REBAIXO_L])
                cube([CAB_C - 2*CAB_PAREDE - 2*LABIO + 2*REBAIXO_L, REBAIXO + 1, CAV_A - 2*LABIO + 2*REBAIXO_L]);
        }
        // furos de passagem dos parafusos (sem porca cativa)
        for (x = [X_E1, X_E2]) translate([x, Y_HASTE, Z_CAB_TOPO - CAB_A - e]) {
            cylinder(d = PARAF_D, h = FUNDO + 1);
            // anel por fora: enche-se de cola antes de apertar -> a cabeça do parafuso esmaga-a (junta)
            if (ANEL_COLA > 0) cylinder(d = PCAB_D + 3, h = ANEL_COLA);
        }
        if (ANEL_COLA > 0) translate([X_NTC, Y_HASTE, Z_CAB_TOPO - CAB_A - e]) cylinder(d = NTC_D + 4, h = ANEL_COLA);
        // NTC (gota com termoretrátil, ou tubo de inox), atravessa o fundo da cabeça
        translate([X_NTC, Y_HASTE, Z_CAB_TOPO - CAB_A - e]) cylinder(d = NTC_D, h = CAB_A);
        // fixação à caixa (M3, porca por baixo da flange)
        for (f = FLANGE_FUROS) translate([f[0], f[1], -e]) {
            cylinder(d = 3.3, h = FLANGE_E + 2*e);
            cylinder(d = 6.4, h = 2.6, $fn = 6);      // porca M3 por baixo
        }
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
        color("silver") cylinder(d = PARAF_D - 0.3, h = PARAF_L);                                    // rosca
        color("#b87333") translate([0, 0, PARAF_SAI + FUNDO]) cylinder(d = PORCA_DC + 2, h = TERMINAL_E);          // olhal
        color("silver") translate([0, 0, PARAF_SAI + FUNDO + TERMINAL_E]) cylinder(d = PORCA_DC - 0.2, h = PORCA_H, $fn = 6); // porca
        color("silver") translate([0, 0, -PCAB_H]) cylinder(d = PCAB_D, h = PCAB_H, $fn = ELETRODO == "M8" ? 6 : 32); // cabeça
    }
    color("#333") translate([X_NTC, Y_HASTE, Z_CAB_TOPO - CAB_A - NTC_SAI]) cylinder(d = NTC_D - 0.3, h = NTC_SAI + FUNDO);
}
module cola() {   // cola quente: cavidade + janela (entra pela janela) + tampão no topo do canal
    color("#f3e9b5", 0.9) {
        translate([-CAB_C/2 + CAB_PAREDE, Y_HASTE - CAB_P/2 + CAB_PAREDE, Z_CAV])
            cube([CAB_C - 2*CAB_PAREDE, CAB_P - 2*CAB_PAREDE, CAV_A]);
        if (JANELA) translate([-CAB_C/2 + CAB_PAREDE + LABIO, Y_HASTE, Z_CAV + LABIO])
            cube([CAB_C - 2*CAB_PAREDE - 2*LABIO, CAB_P/2 - REBAIXO, CAV_A - 2*LABIO]);
        translate([0, Y_HASTE, Z_CAV + CAV_A - e]) cylinder(d = CANAL_D, h = CAB_PAREDE + 6);  // a cola sobe ~6 mm no canal
        translate([0, Y_HASTE, FLANGE_E - 4]) cylinder(d = CANAL_D, h = 4);                    // tampão no topo (lado seco)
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
    cola();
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
    color("#f3e9b5") render() intersection() { cola(); fatia(); }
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
