# Etapa 14 · Biomas e vegetação potencial

## Validação sequencial

| Versão | Suíte nativa em Release | Roteiros Godot executados antes da próxima etapa |
|---|---:|---|
| 0.11.0 | 107/107 | Oito roteiros anteriores, incluindo atmosfera e água |
| [0.12.0](etapa12-medicoes.md) | 111/111 | Clima, radiação e água |
| [0.13.0](etapa13-medicoes.md) | 116/116 | Solo, clima, química e água |
| 0.14.0 | 121/121 | Onze de onze, incluindo os oito anteriores e as três etapas |

A [suíte de biomas](../tests/biomes_tests.cpp) cobre os 15 ambientes com entradas controladas e verifica a espera de 28 avaliações. Nas seeds 55, 341 e 7124, o desenho de quatro chunks em ordem inversa coincide byte por byte com uma imagem de 1.024². Os inventários de água, solo, clima e a classificação ficaram intactos. O [teste do Godot](../tests/biomes_smoke.gd) compara os pixels antes e depois de mover a câmera, alterar o zoom e alternar modos e vegetação, com renderização livre e limitada a 120. Também compara atmosfera, solo, água e propriedades solares. O aviso do Godot sem janela sobre leitura de certificados raiz no Windows permaneceu. Os testes são locais, sem rede.

Foram lidas cópias de revisões das versões [0.11](../tests/fixtures/universe-0.11.bin), [0.12](../tests/fixtures/universe-0.12.bin) e [0.13](../tests/fixtures/universe-0.13.bin). A última conserva 25 mol de entrada de nitrato. O teste da versão atual salva após seis horas e compara o próximo ciclo com a execução contínua. A primeira tentativa de teste chamava iniciar sobre um relógio pausado. A correção usa retomar e exige que o contador avance. A leitura não modifica os arquivos de origem.

## Ensaio prolongado

O [ensaio anual](../tests/measure_environment_year.ps1) em 8 × 8 células usou a seed 590, 10⁶ kg de água a 293,15 K e 125 mol de KNO₃ como entradas. Avançar o relógio em lotes de um dia agenda todos os passos de 1/60 s. Após cada lote são validados os estoques de sais e sedimentos, o ar, a janela climática e os balanços. O ano de 365 dias levou 68,68 s na execução registrada, com outros testes locais em paralelo. Essa duração não serve como comparação isolada de desempenho. O ensaio padrão de regressão executa sete dias desse caso e 72 horas em duas regiões, com ciclo da água, calor e sal.

| Verificação final | Resultado |
|---|---:|
| Ticks executados | 1.892.160.000 |
| Avaliações de bioma / revisões aceitas | 1.460 / 50 |
| Primeiro dia com clima consolidado | 360 |
| Resíduo de água / inventário natural | −1,190 × 10⁻¹² |
| Resíduo de energia do balanço hídrico e atmosférico / energia | −1,481 × 10⁻¹² |
| Resíduo radiativo / energia incidente | +6,462 × 10⁻¹⁴ |
| Pico residente do processo de teste | 6,21 MiB |

Depois da inicialização, a memória privada amostrada ficou entre 1,58 e 1,68 MiB. Não se observou crescimento contínuo nesse ensaio. Isso não exclui vazamentos em outros cenários. A grade tem apenas uma coluna atmosférica. O teste mede estabilidade, rotação do histórico e conservação, sem avaliar transporte de longa distância ou validar uma climatologia real. A circulação lateral é exercitada por testes separados. [Evolução das grandezas](biomes-year.txt) · [Amostras do processo](biomes-year.csv)

## Como interpretar as medições

A vegetação ficou ativa nas duas rodadas. O cenário de carga também recebe 100 mol de nitrato de potássio. A recarga exige igualdade do tick e dos diagnósticos salvos, incluindo o bioma do centro. A câmera testa a navegação repetida com cache e cruzamento dos níveis de detalhe. O custo isolado de biomas é medido numa cópia do estado após o laço de 600 ticks. O agendador só executa essa rotina a cada seis horas, portanto não houve uma revisão semanal dentro de cada amostra de quatro segundos. A medição de solo faz parte do custo hídrico.

[Modelo, regras e capturas de duas seeds](biomas.md) · [Mapas climáticos](etapa12-medicoes.md)

## Cenário de referência

Release x64 em Windows, Godot 4.8, OpenGL Compatibility, Intel Iris Xe, 1.152 × 768, VSync desligada, janela oculta. Duas execuções com seed 425729344589, 4.096² células. Cada fase tem 1 s de aquecimento e 4 s de amostra. O cenário integrado usa quatro regiões térmicas, um corpo, 100 recipientes químicos, injeção controlada de água, sal e CO₂. A câmera alterna zoom de 4 a 12 durante o deslocamento. As colunas mostram medianas. A faixa entre parênteses indica os extremos. A CPU soma os núcleos lógicos do processo, cada um com 100%. RAM é o conjunto residente médio. O 1% low é o inverso da duração média do 1% de quadros mais lentos e P99 é o percentil 99 do tempo de quadro.

| Ensaio | FPS e faixa | 1% low | P99 ms | Ticks/s | CPU % | MiB |
|---|---:|---:|---:|---:|---:|---:|
| Livre | 2182,72 (2036,50–2328,94) | 1017,68 | 0,824 | 60,00 | 70,58 | 782,81 |
| 120 | 120,03 (120,02–120,03) | 117,74 | 8,404 | 59,89 | 37,31 | 781,05 |
| 4 regiões · livre | 2581,42 (2368,09–2794,75) | 1258,61 | 0,666 | 60,12 | 79,27 | 752,62 |
| 4 regiões · 120 | 120,02 (120,02–120,02) | 118,19 | 8,384 | 60,01 | 23,41 | 757,41 |
| Câmera · 120 | 120,02 (120,02–120,03) | 114,75 | 8,447 | 60,14 | 48,03 | 858,88 |
| Integrado · 1× | 120,02 (120,02–120,02) | 117,61 | 8,438 | 59,89 | 25,23 | 865,33 |
| Integrado · 5× | 119,12 (118,61–119,63) | 62,60 | 8,633 | 299,68 | 26,12 | 862,11 |
| Integrado · 10× | 117,59 (116,24–118,95) | 41,30 | 8,541 | 599,71 | 28,09 | 853,95 |

| Operação | Mediana (mín–máx) |
|---|---:|
| Geração da geografia, ms | 6854,86 (6650,86–7058,87) |
| Até primeira revisão, ms | 11140,83 (10977,37–11304,28) |
| Gravar, ms | 2005,56 (1930,24–2080,89) |
| Ler, ms | 2762,67 (2703,47–2821,87) |
| Revisão, bytes | 108445713 (108445342–108446084) |
| Pico residente, MiB | 1503,89 (1503,85–1503,93) |

A primeira revisão inclui a inicialização dos sistemas. O pico observado no cenário ficou abaixo de 3 GB. A janela de medição é curta e a avaliação gráfica não mede a frequência do monitor. O FPS livre varia entre execuções. Estes números não isolam causalidade.

## Custo nativo

Três repetições do cenário Integrated em Google Benchmark, tempo mínimo de 0,25 s. O total mede o tempo real de 600 ticks com geração fora do laço. Os custos individuais são amostras da última chamada de cada sistema por repetição, com frequências diferentes. Não se deve somá-los para prever o tempo do quadro.

| Sistema | ms, mediana (mín–máx) |
|---|---:|
| 600 ticks | 88,7680 (88,6721–108,4899) |
| Ar | 1,1250 (1,0491–1,1477) |
| Térmica | 0,5217 (0,5081–0,5682) |
| Água | 75,4589 (74,0332–81,2721) |
| Clima | 6,7270 (5,8873–6,8073) |
| Solo | 6,2334 (5,6686–6,4757) |
| Biomas | 12,4708 (12,3920–13,6444) |

[Rodadas gráficas](biomes-rodadas.csv) · [Custos nativos](biomes-nativo.csv) · [Ensaio](../tests/environment_render.gd) · [Extração](../tests/environment_metrics.py)

### Operações isoladas da 0.14

Outras três repetições de ModuleStep em Release usam um corpo, 100 recipientes e quatro regiões no mundo de referência. O passo solar e o térmico usam a rede isolada. Esses valores em microssegundos servem para examinar as rotinas individuais. Os resultados acoplados em milissegundos acima incluem as interações ambientais.

| Sistema | µs reais, mediana (mín–máx) |
|---|---:|
| Mecânica · 1 tick | 0,247 (0,240–0,255) |
| Química · 0,25 s | 8,735 (8,704–8,857) |
| Sol · 1 s | 521,700 (516,965–543,598) |
| Rede térmica · 1 s | 449,597 (427,289–481,688) |

[Rodadas isoladas](biomes-modulos.csv) · [Implementação dos ensaios](../benchmarks/environment.cpp)

## Comparação no mesmo computador

| Versão | FPS livre | Câmera · FPS | Câmera · 1% low | Câmera · P99 ms | Integrado 10× · ticks/s | Pico máximo MiB | 600 ticks · ms |
|---|---:|---:|---:|---:|---:|---:|---:|
| 0.12 | 1735,71 | 120,02 | 117,75 | 8,44 | 600,09 | 1282,44 | 61,31 (59,69–65,73) |
| 0.13 | 1548,62 | 120,04 | 116,11 | 8,57 | 599,99 | 1400,13 | 96,42 (95,96–171,91) |
| 0.14 | 2182,72 | 120,02 | 114,75 | 8,45 | 599,71 | 1503,93 | 88,77 (88,67–108,49) |

A câmera atingiu cerca de 120 FPS nas seis amostras. Com vegetação, o 1% low durante a navegação ficou entre 112,62 e 116,88 FPS. Os FPS livres da janela oculta e as faixas de tempo nativo variaram consideravelmente. Em particular, os intervalos de 600 ticks de 0.13 e 0.14 se sobrepõem. Não há evidência suficiente para atribuir um ganho de velocidade à vegetação.

**Limite observado em aceleração.** O cenário integrado a 1× manteve 120,02 FPS e 1% low de 117,61. A 5× e 10× ocorreram pausas pontuais. A 10×, o 1% low variou de 24,83 a 57,76 FPS apesar da média próxima a 118 FPS e da cadência de cerca de 600 ticks/s. O P99 pode deixar essas poucas pausas de fora. Estas rodadas não isolam a causa. A carga nativa inclui atualizações esporádicas mais longas que um quadro, em especial a rotina de água. Não se garante 120 FPS constantes sob aceleração.

## Reprodução

Use o [ambiente local da raiz](../README.md). Para os tempos gráficos, rode duas vezes o script de medição com a extensão Release da etapa correspondente. O argumento de ambiente identifica a saída, não muda a versão compilada. Cada execução usa um repositório isolado em build. Os CSVs das etapas intermediárias foram gravados antes de avançar a versão.

~~~bat
cmake --build --preset core-release
ctest --preset core-release
cmake --build --preset release --target xy_integration
build\core-release\xy_benchmarks.exe "--benchmark_filter=Integrated|ModuleStep" --benchmark_repetitions=3 --benchmark_min_time=0.25s
powershell -NoProfile -ExecutionPolicy Bypass -File tests\measure_environment_year.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tests\measure_game.ps1 -EnvironmentModel biomes
powershell -NoProfile -ExecutionPolicy Bypass -File tests\measure_game.ps1 -EnvironmentModel biomes
python tests\environment_metrics.py biomes --output build\biomes-rodadas.csv
~~~
