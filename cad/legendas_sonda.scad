// =====================================================================
//  Fiel Amigo — vista de frente da sonda v2 com legendas (só para ver)
//  Usa as variáveis de sonda_v2.scad. Renderizar com câmara ortogonal
//  a olhar do lado da água (y negativo).
// =====================================================================
include <sonda_v2.scad>
PECA = "nenhuma";   // desliga a montagem automática do sonda_v2.scad

TXT  = 4.5;   // tamanho do texto
Y_F  = Y_HASTE - HASTE_P/2 - 6;   // plano das legendas, à frente da sonda
X_TX = CAB_C/2 + 28;              // coluna de texto à direita
X_TX2 = -CAB_C/2 - 28;            // coluna de texto à esquerda

module seta(de, ate, cor = "#c0392b") color(cor) hull() {
    translate(de) sphere(d = 0.9, $fn = 8);
    translate(ate) sphere(d = 0.9, $fn = 8);
}
module legenda(txt, ponto, xt, zt, alinh = "left", cor = "#c0392b") {
    seta([xt + (alinh == "left" ? -2 : 2), Y_F, zt + TXT/3], [ponto[0], Y_F, ponto[1]], cor);
    color(cor) translate([ponto[0], Y_F, ponto[1]]) rotate([90, 0, 0]) cylinder(d = 2.4, h = 0.5, $fn = 16);
    color("#222") translate([xt, Y_F, zt]) rotate([90, 0, 0])
        linear_extrude(0.5) text(txt, size = TXT, halign = alinh, font = "Liberation Sans:style=Bold");
}

Z_BASE = Z_CAB_TOPO - CAB_A;          // fundo da cabeça

montagem();
// a borda da taça, só o contorno, para referência
color("#bbb", 0.4) translate([-60, -BORDA_E/2, -IMERSAO - 20]) cube([120, BORDA_E, IMERSAO + 20]);

legenda("NTC 10k (gota + termoretratil)", [X_NTC, Z_BASE - NTC_SAI + 1],  X_TX, Z_BASE - 18);
legenda("anel de cola a volta do NTC",    [X_NTC, Z_BASE + 0.5],          X_TX, Z_BASE - 6);
legenda(str("parafuso ", ELETRODO, " = SAL"),    [X_E1, Z_BASE - SALIENCIA/2], X_TX2, Z_BASE - 22, "right");
legenda(str("parafuso ", ELETRODO, " = COMUM"),  [X_E2, Z_BASE - SALIENCIA/2], X_TX,  Z_BASE - 32);
legenda("aleta (sem ponte de gota)",      [X_ALETA, Z_BASE - ALETA_SAI + 3], X_TX2, Z_BASE - 36, "right");
legenda("cavidade cheia de cola quente",  [-CAB_C/2 + 6, Z_CAV + CAV_A/2], X_TX2, Z_CAV + 2, "right");
legenda("janela (face de tras)",          [CAB_C/2 - 6, Z_CAV + CAV_A/2],  X_TX,  Z_CAV + 6);
legenda("linha MIN: agua acima daqui",    [HASTE_L/2, Z_CAB_TOPO + NIVEL_ACIMA], X_TX, Z_CAB_TOPO + NIVEL_ACIMA + 4);
legenda("canal dos 4 fios",               [0, Z_CAB_TOPO + 20],  X_TX2, Z_CAB_TOPO + 18, "right");
legenda("caixa seca: ESP32 + ADS1115",    [-EXT_C/2 + 8, FLANGE_E + EXT_A/2], X_TX2, FLANGE_E + EXT_A + 8, "right", "#2c3e50");
legenda("borda da taca",                  [-40, -6],  X_TX2, 8, "right", "#7f8c8d");
