# CAD — Fiel Amigo

Modelos OpenSCAD paramétricos (variáveis no topo de cada ficheiro, comentadas).
Abrir no OpenSCAD e usar o Customizer para mudar medidas. **Tudo o que diz `MEDIR` é valor típico: confirmar com paquímetro ou régua.**

| Ficheiro | O que é |
|---|---|
| `circuito_atual.scad` | O protótipo tal como está hoje: 2 breadboards, ESP32 NodeMCU USB-C, ADS1115, R1 1 kΩ, sonda de 2 pinos Dupont com estabilizador, NTC (ainda não ligado, a cinzento). Só para visualizar. |
| `sonda_v2.scad` | Próxima versão: caixa seca + pinça de borda + cabeça com 2 parafusos de inox, aleta e NTC encapsulado. `ELETRODO = "M8"` (por defeito, os M8×30 A2 que temos) ou `"M3"`. `PECA = montagem / explodido / corte / caixa / tampa / pinca`. |
| `stl/` | STL prontos: `caixa`, `tampa`, `pinca_M8` (a imprimir já) e `pinca_M3` (se aparecerem M3). |
| `img/` | Renders. |

![circuito atual](img/circuito_atual.png)
![sonda v2](img/sonda_v2_montagem.png)
![corte M8](img/sonda_v2_corte.png)
![corte M3](img/sonda_v2_corte_M3.png)

## Sonda v2: como funciona

- **Caixa seca** por cima da borda: ESP32 + ADS1115 soldados (ou em barras fêmea) numa placa perfurada 7×5 cm. Tampa com 4 parafusos M3 e ranhura para junta. Furo de LED verde/vermelho na tampa.
- **Pinça de borda**: haste por dentro + gancho por fora; a borda da taça fica entalada → **a profundidade de imersão é sempre a mesma** (`IMERSAO`). Linha **MIN** gravada na haste: a água tem de ficar acima dela.
- **Cabeça (rev. 29/11, issue #13)**: 2 parafusos de inox a apontar para baixo, escolhidos com `ELETRODO`:

  | | M8×30 A2 (temos) | M3×16 A2/A4 |
  |---|---|---|
  | Distância entre eixos | 22 mm (as cabeças têm ~15 mm entre cantos) | 15 mm |
  | Furo / porca cativa | 8,5 mm / M8, 13 mm entre faces | 3,3 mm / M3, 5,5 mm |
  | Elétrodo fora da cabeça | 15,3 mm (10 de rosca + cabeça) | 11 mm |
  | Cabeça impressa | 58 × 20 × 28 mm | 42 × 14 × 16 mm |

  A **aleta** de 2 mm entre eles passa 3 mm além das pontas: quando se tira a sonda, uma gota não fica a fazer ponte. **NTC** (gota 10k com termoretrátil, `NTC_D = 4`) a 13 mm da cabeça do parafuso mais próximo.
- Por dentro: cada parafuso leva uma **porca cativa** (o sextavado impede-a de rodar) que aperta o fio: terminal de olhal ou fio descarnado enrolado com anilha. Depois **enche-se a cavidade** pelos **2 furos de enchimento Ø8** no topo da cabeça (um enche, o outro deixa sair o ar), até tapar as porcas e os fios, e o canal até ~1 cm acima da linha MIN.
- `IMERSAO` passou para 70 mm por defeito (a cabeça M8 é mais alta). Se a água não chegar à linha MIN, o OpenSCAD avisa.

## Opções de vedação

| Opção | Bom para | Contras |
|---|---|---|
| **Cola quente** | Fixar coisas, protótipo rápido | Descola do PETG e do inox com o tempo, amolece a ~60 °C, deixa micro-fugas → leitura deriva (foi o que aconteceu com as pontas antigas) |
| **Epóxi 2 componentes** (5 min ou, melhor, de vazamento/30 min) | **Cabeça e passagem dos parafusos/NTC** | Permanente (não se desmonta), precisa de ~1 h a curar |
| **Termoretrátil com cola** (adhesive-lined 3:1) | Emendas de fios, entrada do NTC | Só vedação local |
| **O-ring / cordão de silicone Ø2 mm** | Tampa da caixa (abre e fecha) | Precisa de ranhura bem impressa |
| **Bucim PG9** (cabo 4–8 mm) | Entrada do cabo USB-C na caixa | ~1–2 €; o conector USB-C tem de passar no furo de 15,5 mm (MEDIR o cabo) |

**Recomendação:** cabeça **vazada a epóxi** se houver; se não houver, **cola quente bem preenchida** pelos furos de enchimento (encher devagar, com a cabeça virada para cima e já morna, para não ficarem bolhas) e fazer obrigatoriamente o teste de deriva abaixo. Antes de qualquer coisa ir para a água, as pernas do NTC levam termoretrátil, senão a água faz curto entre elas. Resto: (o único sítio que fica submerso), fios com **termoretrátil com cola**, caixa com **tampa + cordão de silicone** e cabo por **bucim PG9** (ou, para a demo, furo + cola quente + laço de gota no cabo). A caixa está por cima da água: só precisa de aguentar salpicos, não imersão.

Impressão (PETG): haste e cabeça com **100 % de enchimento** ou ≥ 6 perímetros (o FDM deixa passar água entre camadas); para ficar mesmo estanque, pincelar a cabeça com uma camada fina de epóxi. Caixa com 0,4 mm × 6 perímetros (`PAREDE = 2.4`). Pinça imprime deitada com a face da água na mesa, sem suportes.

## Montagem (ordem)

1. Imprimir `pinca_M8` (ou `pinca_M3`), `caixa`, `tampa`.
2. Fios SAL e COMUM: terminal de olhal ou ponta descarnada em laço. NTC: soldar 2 fios, termoretrátil em cada perna e outro por cima dos dois.
3. Passar os 4 fios pelo canal, de cima para baixo. Porca no alojamento, parafuso por baixo, fio entre a porca e uma anilha, apertar.
4. NTC no furo, a sair `NTC_SAI` mm. Tapar o furo por fora com fita até o enchimento curar.
5. Encher a cavidade pelos furos de enchimento (epóxi ou cola quente) e o canal até ~1 cm acima de MIN.
6. Aparafusar a pinça ao fundo da caixa (2× M3) + cordão de cola quente à volta do furo dos fios.
7. Eletrónica na caixa, cabo USB-C pelo bucim, tampa. Ligar o NTC: 3V3 → 10 kΩ → A3 → NTC → GND, confirmar que lê a temperatura ambiente e pôr `USAR_NTC = true`.
8. **Recalibrar** com `cal` e a sonda montada: os `CAL_K` atuais (pinos Dupont a 15 mm) não passam para a sonda nova. Mexer cada solução 20–30 s, elétrodos parados, esperar 10 s e usar a média. Repetir o ponto de ~2,2 g/L, que está fora da reta (issue #13).
9. **Teste de deriva**: 30 min numa solução parada e tapada (p. ex. 4,2 g/L), K20 a cada minuto. Se variar mais de ~3 %, há fuga ou os elétrodos estão a mudar.

**Atenção M8:** os M8 têm muito mais área do que as pontas Dupont, por isso a resistência da água cai e o K a 10 g/L vai subir bastante. Ver o K na taça de 10 g/L logo a seguir à montagem: se passar de ~3, o divisor com R1 = 1 kΩ perde resolução nas concentrações altas e vale a pena baixar R1 (p. ex. 330 Ω) e recalibrar. É uma estimativa, só a medição confirma.

## Versão frigorífico (não está aqui)

A demolha deve ser feita no frigorífico (DECO). A resposta ao júri do issue #13: no produto final a sonda fica dentro do frigorífico e a caixa fica por fora da porta, com um cabo fino. O Lucas tem uma versão disso (`caixa.scad` / `sonda.scad`); falta pô-la em `cad/`.

## Lista de compras (v2)

- 2× parafuso M8×30 inox A2 (**já temos**) + 2 porcas M8 + 2 anilhas M8, de inox — ou 2× M3×16 inox + porcas + olhais M3
- O NTC 10k atual com termoretrátil (ou um NTC à prova de água em tubo de inox Ø5: `NTC_D = 5.2`)
- Epóxi 2 componentes (ou cola quente), termoretrátil com cola, bucim PG9, cordão de silicone Ø2 mm (opcional)
- 4× M3×8 (tampa), 2× M3×10 + porca (pinça)
- Placa perfurada 7×5 cm (já na lista), barras fêmea 2,54 mm

## Medidas a confirmar

`BORDA_E` (espessura da borda do recipiente real), `IMERSAO` (da borda até onde podem ficar as pontas: tem de sobrar água por cima da linha MIN), porcas M8 entre faces e altura, cabeça dos M8, `NTC_D` (gota + termoretrátil), `PLACA_C/L`, `COMP_A`, `ESP_FILAS`, conector USB-C do cabo (`BUCIM_FURO`). Uma régua chega: as folgas são largas.
