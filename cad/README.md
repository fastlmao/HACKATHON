# CAD — Fiel Amigo

Modelos OpenSCAD paramétricos (variáveis no topo de cada ficheiro, comentadas).
Abrir no OpenSCAD e usar o Customizer para mudar medidas. **Tudo o que diz `MEDIR` é valor típico: confirmar com paquímetro ou régua.**

| Ficheiro | O que é |
|---|---|
| `circuito_atual.scad` | O protótipo tal como está hoje: 2 breadboards, ESP32 NodeMCU USB-C, ADS1115, R1 1 kΩ, sonda de 2 pinos Dupont com estabilizador, NTC (ainda não ligado, a cinzento). Só para visualizar. |
| `sonda_v2.scad` | Próxima versão: caixa seca + pinça de borda + cabeça com 2 parafusos de inox, aleta e NTC encapsulado. `ELETRODO = "M8"` (por defeito, os M8×30 A2 que temos) ou `"M3"`. `PECA = montagem / explodido / corte / caixa / tampa / pinca`. |
| `stl/` | STL prontos para os M8: `caixa`, `tampa`, `pinca_M8`. Para M3, exportar com `ELETRODO = "M3"`. |
| `img/` | Renders. |

![circuito atual](img/circuito_atual.png)
![sonda v2](img/sonda_v2_montagem.png)
![corte M8](img/sonda_v2_corte.png)
![janela da cabeça](img/sonda_v2_janela.png)

## Sonda v2: como funciona

- **Caixa seca** por cima da borda: ESP32 + ADS1115 soldados (ou em barras fêmea) numa placa perfurada 7×5 cm. Tampa com 4 parafusos M3 e ranhura para junta. Furo de LED verde/vermelho na tampa.
- **Pinça de borda**: haste por dentro + gancho por fora; a borda da taça fica entalada → **a profundidade de imersão é sempre a mesma** (`IMERSAO`). Linha **MIN** gravada na haste: a água tem de ficar acima dela.
- **Cabeça (rev. 29/11, issues #13 e #14)**: 2 parafusos de inox a apontar para baixo, escolhidos com `ELETRODO`:

  | | M8×30 A2 (temos) | M3×16 A2/A4 |
  |---|---|---|
  | Distância entre eixos | 22 mm (as cabeças têm ~15 mm entre cantos) | 15 mm |
  | Furo de passagem | 8,5 mm | 3,3 mm |
  | Fundo da cabeça | 5 mm | 3 mm |
  | Elétrodo na água | 21,7 mm (16,2 de rosca + 5,5 de cabeça) | 11,4 mm |
  | Cabeça impressa | 58 × 20 × 21 mm | 42 × 14 × 15 mm |

  A **aleta** de 2 mm entre eles passa 3 mm além das pontas: quando se tira a sonda, uma gota não fica a fazer ponte. **NTC** (gota 10k com termoretrátil, `NTC_D = 4`) a 13 mm da cabeça do parafuso mais próximo.
- **Sem porca cativa** (só há 1 porca por parafuso): fundo da cabeça → terminal de olhal **M8** (ou anilha + fio enrolado) → porca, apertada com a **chave de 13** pela **janela** que a cabeça tem do lado da parede da taça.
- Depois deita-se a sonda com a janela para cima e **enche-se de cola quente pela janela** até tapar as porcas e os fios. A janela é 1,5 mm mais pequena do que a cavidade (`LABIO`): o bloco de cola fica preso por dentro e não sai mesmo que descole do PETG. À volta da janela há um rebaixo de 1,2 mm para a última camada.
- Por fora, cada parafuso e o NTC têm um **anel rebaixado** de 1,5 mm (`ANEL_COLA`): leva cola antes de apertar e a cabeça do parafuso esmaga-a, como uma junta. É por aqui que a água entraria, ao longo da rosca.
- A haste engrossa sozinha para a porca M8 caber (20 mm em vez de 14) e cresce para dentro da taça. Assim a cabeça não bate na parede da taça, que fecha para dentro à medida que desce.
- **Flange** com 5 mm de espessura, **4 parafusos M3** (porca embutida por baixo) e **2 nervuras** até à haste, porque o cabo USB-C puxa a caixa.
- `IMERSAO` passou para 70 mm por defeito, porque a cabeça M8 é mais alta. Se a água não chegar à linha MIN, o OpenSCAD avisa.

## Vedação: cola quente (não há epóxi)

A cola quente não cola bem ao PETG nem ao inox: agarra-se mal e descola com o tempo. Por isso o desenho não depende da colagem, depende de a cola ficar **presa** (lábio da janela) e **comprimida** (anéis debaixo das cabeças dos parafusos). Regras:

1. **Tudo limpo e seco.** Lavar os parafusos com álcool (sem gordura). Lixar ligeiramente o interior da cavidade e os anéis (lixa 120): a cola agarra muito melhor a superfície áspera.
2. **Aquecer as peças antes**, com o secador (ou uma pistola de calor ao longe), até estarem mornas ao toque (~50 °C, sem amolecer o PETG). Cola quente em plástico frio solidifica logo e fica só pousada: é daí que vêm as fugas.
3. **Anéis primeiro:** encher o anel de cada parafuso e o do NTC, meter o parafuso logo a seguir e apertar a porca enquanto a cola ainda está mole. Deve sair um pouco de cola à volta da cabeça.
4. **Encher a cavidade em 2–3 camadas**, com a janela para cima. Cada camada com o bico encostado ao fundo e a puxar para trás, sem levantar o bico (assim não ficam bolhas). Passar o secador entre camadas, para a camada nova fundir com a de baixo.
5. **Última camada até cobrir o rebaixo** da janela e alisar com uma espátula quente (ou o bico da pistola). Opcional: pressionar por cima um retângulo de PETG ou de plástico enquanto a cola está mole.
6. **Canal:** a cola não desce pelo canal de 6,5 mm. Sobe ~6 mm a partir da cavidade, e chega, porque o canal fica acima da água a partir daí. No topo da flange (lado seco), pôr um tampão de cola à volta dos fios.
7. **Fios:** a água sobe por capilaridade entre o cobre e o isolamento. Na zona que fica dentro da cola, descarnar 5 mm a meio do fio e deixar a cola envolver o cobre. Pernas do NTC com termoretrátil antes de tudo.
8. **Esperar 10 min** a arrefecer antes de pôr na água, e **não usar água quente** na taça: a cola amolece a partir de ~60 °C.
9. **Teste de deriva (obrigatório com cola quente):** 30 min numa solução parada e tapada. Se o K variar mais de ~3 %, há uma fuga. Normalmente está num anel: refazer esse parafuso.

Outras vedações que continuam válidas: **termoretrátil com cola** nas emendas dos fios, **tampa com cordão de silicone Ø2 mm** na caixa e **bucim PG9** para o cabo USB-C (ou, para a demo, furo + cola quente + laço de gota no cabo). A caixa fica por cima da água: só precisa de aguentar salpicos.

Impressão (PETG): haste e cabeça com **100 % de enchimento** ou ≥ 6 perímetros (o FDM deixa passar água entre camadas); sem epóxi, a impressão tem de ser estanque por si: 100 % de enchimento na cabeça e temperatura do bico ~5 °C acima do habitual, para as camadas fundirem bem. Caixa com 0,4 mm × 6 perímetros (`PAREDE = 2.4`). Pinça imprime deitada com a face da água na mesa, sem suportes.

## Ligações (NTC e parafusos)

![onde fica cada coisa](img/sonda_v2_legendas.png)

| Fio da sonda | Liga a | Notas |
|---|---|---|
| Parafuso SAL | nó A0: a perna da R1 (1 kΩ) que não vai ao GPIO25 + fio para o ADS1115 A0 | É o lugar do fio verde de hoje |
| Parafuso COMUM | GPIO26 | É o lugar do fio branco de hoje. Os dois parafusos são iguais: escolher um para SAL e marcar o fio |
| NTC, perna 1 | nó A3: 10 kΩ desde o 3V3 + fio para o ADS1115 A3 | `CANAL_NTC = 3` no firmware |
| NTC, perna 2 | GND | |

Em cada parafuso: olhal M8 cravado ou soldado na ponta do fio, metido entre o fundo da cabeça e a porca. Sem olhal, descarnar 1,5 cm, fazer um laço no sentido dos ponteiros do relógio e apertar com uma anilha por baixo da porca. Na outra ponta dos 4 fios, pôr pinos Dupont macho: a sonda liga-se na breadboard (ou num conector de 4 pinos na placa perfurada) e pode trocar-se sem soldar.

**NTC já na breadboard, para testar antes da sonda nova:** 10 kΩ do carril de 3V3 para uma coluna livre; um jumper dessa coluna para o A3 do ADS1115; o NTC entre essa coluna e o GND. O NTC tem de estar **na mesma água** que os elétrodos (é para compensar a temperatura), por isso vai como apêndice: 2 fios de ~30 cm, termoretrátil em cada perna e outro por cima dos dois, e a ponta tapada com cola quente. Prende-se com fita ao estabilizador da sonda atual, à mesma profundidade e a ≥ 1 cm dos elétrodos. Pôr `USAR_NTC = true`, confirmar no série/na página que lê a temperatura ambiente e, depois, a da água.

## Montagem (ordem)

1. Imprimir `pinca_M8` (deitada, face da água na mesa, janela para cima), `caixa`, `tampa`.
2. Fios SAL e COMUM: terminal de olhal M8 cravado/soldado (ou ponta descarnada em laço + anilha). NTC: soldar 2 fios, termoretrátil em cada perna e outro por cima dos dois.
3. Passar os 4 fios pelo canal, de cima para baixo, até saírem pela janela.
4. Encher de cola o anel de um parafuso, metê-lo por baixo e, pela janela, pôr o olhal e a porca. Apertar com a chave de 13 enquanto a cola está mole. Repetir para o outro.
5. NTC no furo, a sair `NTC_SAI` mm, com cola no anel à volta.
6. Deitar a sonda com a janela para cima, aquecer com o secador e encher a cavidade de cola quente (ver as regras acima). Tampão de cola no topo do canal.
7. Aparafusar a pinça ao fundo da caixa (4× M3, porcas embutidas na flange) + cordão de cola quente à volta do furo dos fios.
8. Eletrónica na caixa, cabo USB-C pelo bucim, tampa. Ligar o NTC: 3V3 → 10 kΩ → A3 → NTC → GND, confirmar que lê a temperatura ambiente e pôr `USAR_NTC = true`.
9. **Recalibrar** com `cal` e a sonda montada: os `CAL_K` atuais (pinos Dupont a 15 mm) não passam para a sonda nova. Mexer cada solução 20–30 s, elétrodos parados, esperar 10 s e usar a média. Repetir o ponto de ~2,2 g/L, que está fora da reta (issue #13).
10. **Teste de deriva**: 30 min numa solução parada e tapada (p. ex. 4,2 g/L), K20 a cada minuto. Se variar mais de ~3 %, há fuga ou os elétrodos estão a mudar.

**Atenção M8:** os M8 têm muito mais área do que as pontas Dupont, por isso a resistência da água cai e o K a 10 g/L vai subir bastante. Ver o K na taça de 10 g/L logo a seguir à montagem: se passar de ~3, o divisor com R1 = 1 kΩ perde resolução nas concentrações altas e vale a pena baixar R1 (p. ex. 330 Ω) e recalibrar. É uma estimativa, só a medição confirma.

## Versão frigorífico (não está aqui)

A demolha deve ser feita no frigorífico (DECO). A resposta ao júri do issue #13: no produto final a sonda fica dentro do frigorífico e a caixa fica por fora da porta, com um cabo fino. O Lucas tem uma versão disso (`caixa.scad` / `sonda.scad`); falta pô-la em `cad/`.

## Lista de compras (v2)

- 2× parafuso M8×30 inox A2 + porcas (**já temos**), **2 terminais de olhal M8** (furo 8,4 mm), chave de 13 — ou 2× M3×16 inox + porcas + olhais M3
- O NTC 10k atual com termoretrátil (ou um NTC à prova de água em tubo de inox Ø5: `NTC_D = 5.2`)
- Cola quente (bastões transparentes, que se vê melhor se há bolhas), lixa 120, álcool, secador, termoretrátil com cola, bucim PG9, cordão de silicone Ø2 mm (opcional)
- 4× M3×8 (tampa), 4× M3×10 + porca (pinça à caixa)
- Placa perfurada 7×5 cm (já na lista), barras fêmea 2,54 mm

## Medidas a confirmar

`BORDA_E` (espessura da borda do recipiente real), `IMERSAO` (da borda até onde podem ficar as pontas: tem de sobrar água por cima da linha MIN), porcas M8 entre faces e altura, cabeça dos M8, `NTC_D` (gota + termoretrátil), `PLACA_C/L`, `COMP_A`, `ESP_FILAS`, conector USB-C do cabo (`BUCIM_FURO`). Uma régua chega: as folgas são largas.
