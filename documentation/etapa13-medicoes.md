# Etapa 13 · Solo

Passaram **116/116 testes nativos** e os roteiros Godot de solo, química, água e clima. Os [casos novos](../tests/soil_tests.cpp) incluem referência de ionização em três temperaturas, limites do pH, dissolução e reprecipitação de calcita, conservação de sais e sedimentos em uma encosta de dois reservatórios, retenção, lixiviação, evaporação de solo exposto, fechamento de entalpia e recarga da [versão 0.12](../tests/fixtures/universe-0.12.bin). Foram comparadas as massas com o inventário geológico nas seeds 17, 91 e 1187. A suíte inclui 72 horas simuladas na grade pequena. Um teste inicialmente exigia evaporação direta dos poros sob inundação completa. A verificação foi dividida entre superfície úmida exposta e superfície inundada, evitando exigir duas fontes na mesma área.

A bancada de química antes esperava pH ausente em água pura. O teste agora exige pH 7 a 25 °C e mantém a prova de neutralização e de conservação dos elementos. Para a solução ácida, a tolerância de pH passou a 10⁻⁸ para acomodar a contribuição dos pares de água. O teste gráfico inclui uma entrada de 100 mol de KNO₃ e compara o estado do solo na recarga. O tempo de solo isolado na tabela mede equilíbrio e deposição. A movimentação, evaporação dos poros e erosão estão incluídas no custo hídrico total.

## Cenário de referência

Release x64 em Windows, Godot 4.8, OpenGL Compatibility, Intel Iris Xe, 1.152 × 768, VSync desligada, janela oculta. Duas execuções com seed 425729344589, 4.096² células. Cada fase tem 1 s de aquecimento e 4 s de amostra. O cenário integrado usa quatro regiões térmicas, um corpo, 100 recipientes químicos, injeção controlada de água, sal e CO₂. A câmera alterna zoom de 4 a 12 durante o deslocamento. As colunas mostram medianas. A faixa entre parênteses indica os extremos. A CPU soma os núcleos lógicos do processo, cada um com 100%. RAM é o conjunto residente médio. O 1% low é o inverso da duração média do 1% de quadros mais lentos e P99 é o percentil 99 do tempo de quadro.

| Ensaio | FPS e faixa | 1% low | P99 ms | Ticks/s | CPU % | MiB |
|---|---:|---:|---:|---:|---:|---:|
| Livre | 1548,62 (1439,74–1657,49) | 640,27 | 1,311 | 60,12 | 151,99 | 788,88 |
| 120 | 120,02 (120,02–120,02) | 117,13 | 8,456 | 60,01 | 59,19 | 787,50 |
| 4 regiões · livre | 1786,57 (1757,21–1815,94) | 690,10 | 1,211 | 60,00 | 154,61 | 759,43 |
| 4 regiões · 120 | 120,02 (120,02–120,02) | 113,55 | 8,512 | 60,01 | 33,82 | 756,98 |
| Câmera · 120 | 120,04 (120,02–120,06) | 116,11 | 8,572 | 60,02 | 22,92 | 753,77 |
| Integrado · 1× | 120,02 (120,02–120,02) | 116,12 | 8,555 | 60,01 | 24,94 | 753,63 |
| Integrado · 5× | 120,00 (119,98–120,02) | 107,29 | 8,457 | 299,69 | 23,84 | 751,48 |
| Integrado · 10× | 120,02 (120,02–120,02) | 116,53 | 8,480 | 599,99 | 30,29 | 750,28 |

| Operação | Mediana (mín–máx) |
|---|---:|
| Geração da geografia, ms | 7103,92 (6655,34–7552,50) |
| Até primeira revisão, ms | 11668,83 (11010,14–12327,53) |
| Gravar, ms | 2078,03 (2038,76–2117,30) |
| Ler, ms | 2861,67 (2818,10–2905,25) |
| Revisão, bytes | 108204138 (108204137–108204140) |
| Pico residente, MiB | 1400,04 (1399,95–1400,13) |

A primeira revisão inclui a inicialização dos sistemas. O pico observado no cenário ficou abaixo de 3 GB. A janela de medição é curta e a avaliação gráfica não mede a frequência do monitor. O FPS livre varia entre execuções. Estes números não isolam causalidade.

## Custo nativo

Três repetições do cenário Integrated em Google Benchmark, tempo mínimo de 0,25 s. O total mede o tempo real de 600 ticks com geração fora do laço. Os custos individuais são amostras da última chamada de cada sistema por repetição, com frequências diferentes. Não se deve somá-los para prever o tempo do quadro.

| Sistema | ms, mediana (mín–máx) |
|---|---:|
| 600 ticks | 96,4151 (95,9557–171,9132) |
| Ar | 1,2839 (1,2051–2,2926) |
| Térmica | 0,5400 (0,4952–1,5114) |
| Água | 87,9900 (78,7282–153,3958) |
| Clima | 6,5488 (6,4454–14,5661) |
| Solo | 7,0235 (5,8315–21,2852) |

[Rodadas gráficas](soil-rodadas.csv) · [Custos nativos](soil-nativo.csv) · [Ensaio](../tests/environment_render.gd) · [Extração](../tests/environment_metrics.py)
