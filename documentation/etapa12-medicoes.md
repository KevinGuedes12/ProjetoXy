# Etapa 12 · Clima

A base 0.11 foi verificada antes da implementação com 107 testes nativos e oito testes do Godot. Passaram 111/111 casos C++ da 0.12, incluindo o ensaio de 72 horas físicas em 16 × 8, e os roteiros de clima, radiação e água. Os [testes de clima](../tests/climate_tests.cpp) verificam as duas correntes infravermelhas, alterações de CO₂ e vapor, repouso hidrostático, circulação térmica, fechamento em três seeds e continuidade após leitura da [amostra 0.11](../tests/fixtures/universe-0.11.bin). A base de observações começa vazia. O teste de recarga compara o estado climático após outros 3.600 ticks.

As imagens do [ensaio controlado](../tests/climate_gallery.gd) usam a seed 425729344589 em 1.024². Para tornar visível a relação entre condensado e chuva, foi acrescentado vapor com a operação do laboratório antes de 120 s de simulação. A radiação e a precipitação resultam das equações normais do motor.

[Nebulosidade](etapa12/clima-44.png) · [Chuva acumulada](etapa12/clima-41.png) · [Saldo radiativo](etapa12/clima-46.png)

## Cenário de referência

Release x64 em Windows, Godot 4.8, OpenGL Compatibility, Intel Iris Xe, 1.152 × 768, VSync desligada, janela oculta. Duas execuções com seed 425729344589, 4.096² células. Cada fase tem 1 s de aquecimento e 4 s de amostra. O cenário integrado usa quatro regiões térmicas, um corpo, 100 recipientes químicos, injeção controlada de água, sal e CO₂. A câmera alterna zoom de 4 a 12 durante o deslocamento. As colunas mostram medianas. A faixa entre parênteses indica os extremos. A CPU soma os núcleos lógicos do processo, cada um com 100%. RAM é o conjunto residente médio. O 1% low é o inverso da duração média do 1% de quadros mais lentos e P99 é o percentil 99 do tempo de quadro.

| Ensaio | FPS e faixa | 1% low | P99 ms | Ticks/s | CPU % | MiB |
|---|---:|---:|---:|---:|---:|---:|
| Livre | 1735,71 (1692,62–1778,80) | 878,29 | 0,975 | 60,12 | 151,28 | 735,16 |
| 120 | 120,02 (120,02–120,02) | 116,97 | 8,463 | 60,01 | 59,46 | 732,69 |
| 4 regiões · livre | 1863,41 (1836,95–1889,88) | 862,06 | 1,030 | 60,00 | 152,46 | 696,79 |
| 4 regiões · 120 | 120,02 (120,02–120,03) | 118,44 | 8,396 | 60,01 | 35,50 | 693,87 |
| Câmera · 120 | 120,02 (120,02–120,02) | 117,75 | 8,444 | 60,01 | 23,06 | 690,70 |
| Integrado · 1× | 120,02 (120,02–120,02) | 117,25 | 8,502 | 60,01 | 21,55 | 690,51 |
| Integrado · 5× | 120,02 (120,02–120,02) | 116,44 | 8,540 | 299,92 | 22,23 | 688,26 |
| Integrado · 10× | 120,02 (120,02–120,02) | 117,83 | 8,454 | 600,09 | 25,91 | 687,15 |

| Operação | Mediana (mín–máx) |
|---|---:|
| Geração da geografia, ms | 6846,10 (6750,85–6941,35) |
| Até primeira revisão, ms | 10828,79 (10763,13–10894,45) |
| Gravar, ms | 1837,97 (1746,41–1929,52) |
| Ler, ms | 2377,16 (2355,97–2398,36) |
| Revisão, bytes | 102915884 (102914964–102916804) |
| Pico residente, MiB | 1277,44 (1272,43–1282,44) |

A primeira revisão inclui a inicialização dos sistemas. O pico observado no cenário ficou abaixo de 3 GB. A janela de medição é curta e a avaliação gráfica não mede a frequência do monitor. O FPS livre varia entre execuções. Estes números não isolam causalidade.

## Custo nativo

Três repetições do cenário Integrated em Google Benchmark, tempo mínimo de 0,25 s. O total mede o tempo real de 600 ticks com geração fora do laço. Os custos individuais são amostras da última chamada de cada sistema por repetição, com frequências diferentes. Não se deve somá-los para prever o tempo do quadro.

| Sistema | ms, mediana (mín–máx) |
|---|---:|
| 600 ticks | 61,3122 (59,6878–65,7309) |
| Ar | 0,8566 (0,8373–0,9765) |
| Térmica | 0,4413 (0,4061–0,4553) |
| Água | 45,1836 (43,1345–47,9288) |
| Clima | 5,3889 (5,0456–5,4360) |

[Rodadas gráficas](climate-rodadas.csv) · [Custos nativos](climate-nativo.csv) · [Ensaio](../tests/environment_render.gd) · [Extração](../tests/environment_metrics.py)
