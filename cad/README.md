# CAD — Fiel Amigo

Modelos OpenSCAD paramétricos (variáveis no topo de cada ficheiro, comentadas).
Abrir no OpenSCAD e usar o Customizer para mudar medidas. **Tudo o que diz `MEDIR` é valor típico: confirmar com paquímetro.**

| Ficheiro | O que é |
|---|---|
| `circuito_atual.scad` | O protótipo tal como está hoje: 2 breadboards, ESP32 NodeMCU USB-C, ADS1115, R1 1 kΩ, sonda de 2 pinos Dupont com estabilizador, NTC (ainda não ligado, a cinzento). Só para visualizar. |
| `sonda_v2.scad` | Próxima versão: caixa seca + pinça de borda + cabeça com 2 parafusos M3 de inox, aleta e NTC encapsulado. `PECA = montagem / explodido / corte / caixa / tampa / pinca`. |
| `stl/` | STL prontos das 3 peças a imprimir (com os valores por defeito). |
| `img/` | Renders. |

![circuito atual](img/circuito_atual.png)
![sonda v2](img/sonda_v2_montagem.png)
![corte](img/sonda_v2_corte.png)

## Sonda v2: como funciona

- **Caixa seca** por cima da borda: ESP32 + ADS1115 soldados (ou em barras fêmea) numa placa perfurada 7×5 cm. Tampa com 4 parafusos M3 e ranhura para junta. Furo de LED verde/vermelho na tampa.
- **Pinça de borda**: haste por dentro + gancho por fora; a borda da taça fica entalada → **a profundidade de imersão é sempre a mesma** (`IMERSAO`). Linha **MIN** gravada na haste: a água tem de ficar acima dela.
- **Cabeça**: 2 parafusos **M3 inox A2/A4** a apontar para baixo, `ELET_DIST = 15 mm` entre eixos (igual ao protótipo). A **aleta** de 2 mm entre eles passa 3 mm além das pontas: quando se tira a sonda, uma gota não fica a fazer ponte entre os elétrodos. **NTC** num tubo de inox Ø5 (ou gota de vidro) a 13 mm do elétrodo mais próximo.
- Por dentro: cada parafuso leva uma **porca cativa** que aperta um **terminal de olhal** cravado/soldado ao fio. Depois **vaza-se epóxi** pelo canal da haste até ~1 cm acima da linha MIN. Só inox, epóxi e o NTC tocam na água.

## Opções de vedação

| Opção | Bom para | Contras |
|---|---|---|
| **Cola quente** | Fixar coisas, protótipo rápido | Descola do PETG e do inox com o tempo, amolece a ~60 °C, deixa micro-fugas → leitura deriva (foi o que aconteceu com as pontas antigas) |
| **Epóxi 2 componentes** (5 min ou, melhor, de vazamento/30 min) | **Cabeça e passagem dos parafusos/NTC** | Permanente (não se desmonta), precisa de ~1 h a curar |
| **Termoretrátil com cola** (adhesive-lined 3:1) | Emendas de fios, entrada do NTC | Só vedação local |
| **O-ring / cordão de silicone Ø2 mm** | Tampa da caixa (abre e fecha) | Precisa de ranhura bem impressa |
| **Bucim PG9** (cabo 4–8 mm) | Entrada do cabo USB-C na caixa | ~1–2 €; o conector USB-C tem de passar no furo de 15,5 mm (MEDIR o cabo) |

**Recomendação:** cabeça **vazada a epóxi** (o único sítio que fica submerso), fios com **termoretrátil com cola**, caixa com **tampa + cordão de silicone** e cabo por **bucim PG9** (ou, para a demo, furo + cola quente + laço de gota no cabo). A caixa está por cima da água: só precisa de aguentar salpicos, não imersão.

Impressão (PETG): haste e cabeça com **100 % de enchimento** ou ≥ 6 perímetros (o FDM deixa passar água entre camadas); para ficar mesmo estanque, pincelar a cabeça com uma camada fina de epóxi. Caixa com 0,4 mm × 6 perímetros (`PAREDE = 2.4`). Pinça imprime deitada com a face da água na mesa, sem suportes.

## Montagem (ordem)

1. Imprimir `pinca`, `caixa`, `tampa`.
2. Cravar/soldar terminais de olhal M3 em 2 fios (SAL, COMUM) + soldar 2 fios ao NTC; termoretrátil com cola nas soldas.
3. Passar os 4 fios pelo canal, de cima para baixo. Parafusos inox por baixo, porca + olhal por dentro, apertar.
4. NTC no furo, a sair `NTC_SAI` mm. Tapar o fundo do furo por fora com fita até curar.
5. Pinça de pé, vazar epóxi pelo canal até ~1 cm acima de MIN. Curar.
6. Aparafusar a pinça ao fundo da caixa (2× M3) + cordão de cola quente à volta do furo dos fios.
7. Eletrónica na caixa, cabo USB-C pelo bucim, tampa.
8. **Recalibrar** (comando `cal` no série): a geometria da célula mudou, os `CAL_K` atuais deixam de valer.

## Lista de compras (v2)

- 2× parafuso M3×16 inox A2/A4 (cabeça cilíndrica) + 2 porcas M3 inox + 2 terminais de olhal M3
- 1× NTC 10k B3950 à prova de água (tubo de inox Ø5) — ou o NTC atual encapsulado em epóxi
- Epóxi 2 componentes, termoretrátil com cola, bucim PG9, cordão de silicone Ø2 mm (opcional)
- 4× M3×8 (tampa), 2× M3×10 + porca (pinça)
- Placa perfurada 7×5 cm (já na lista), barras fêmea 2,54 mm

## Medidas a pedir (paquímetro)

`BORDA_E` (espessura da borda do recipiente real), `IMERSAO` (altura da água desde a borda), `PLACA_C/L`, `COMP_A`, `ESP_FILAS`, `NTC_D`, diâmetro do conector USB-C do cabo (`BUCIM_FURO`).
