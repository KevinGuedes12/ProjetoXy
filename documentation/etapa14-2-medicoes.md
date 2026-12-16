# Etapa 14.2 · Validação e desempenho

[Implementação e reprodução](etapa14-2.md) · [Medições 0.14.1](etapa14-1-medicoes.md) · [Dados nativos](nativo-142.txt) · [Rodadas gráficas](velocidades-142.csv)

## Água no mundo padrão

Seed 425729344589, 4.096 × 4.096 células de 10 m, 16.384 chunks, 132.426 bacias locais e 363.707 ligações. Sem intervenções. A área abaixo soma as células com lâmina positiva nas bacias inicialmente secas. Não inclui chuva nos poros ou a área dos rios preexistentes.

| Instante | 0.14.1 em km² | 0.14.2 em km² | Mesma câmera em (2488, 1303), zoom 5 |
|---|---:|---:|---|
| Inicial | 0 | 0 | [Antes](etapa14-2/v141-0.png) · [Depois](etapa14-2/v142-0.png) |
| 10 segundos | 7,4724 | 3,2394 | [Antes](etapa14-2/v141-10.png) · [Depois](etapa14-2/v142-10.png) |
| 1 minuto | 15,9866 | 8,4323 | [Antes](etapa14-2/v141-60.png) · [Depois](etapa14-2/v142-60.png) |
| 10 minutos | 13,5871 | 8,8108 | [Antes](etapa14-2/v141-600.png) · [Depois](etapa14-2/v142-600.png) |
| 1 hora | — | 6,4707 | [Antes](etapa14-2/v141-3600.png) · [Depois](etapa14-2/v142-3600.png) |
| 12 horas | — | 4,6058 | Medição nativa |
| 24 horas | — | 4,4624 | Medição nativa |

O avanço apareceu também no núcleo sem renderização. A primeira hora foi seca. A altura dos rios acima das margens e a soma dos fluxos nas confluências explicam o excesso inicial. A correção reduziu a área atingida em 47,3% no primeiro minuto e 35,2% aos dez minutos. A água ainda desce, infiltra e preenche depressões. A série não sustenta a hipótese de uma expansão contínua em todo o mapa.

O maior desvio absoluto de nível nas bacias oceânicas ainda molhadas foi 6,95 m ao fim do dia, com mudança de -0,0035% na área oceânica. A maior profundidade local em terreno originalmente seco chegou a 53,65 m em (2888, 952). A [sondagem local](depressao-142.txt) encontrou uma depressão de 226 células com fundo a 1.164,80 m. A passagem mais baixa, junto a um rio, fica a 1.219,31 m. A diferença de 54,51 m permite acomodar a profundidade observada. Dois trechos fluviais vizinhos já tinham carga acima de suas soleiras na abertura. A variação oceânica local ainda merece revisão. A área total não garante que cada margem esteja calibrada. Em particular, o modelo representa um rio por trechos e não resolve a dinâmica de ondas. A validade verificada é numérica e de inventário.

## Validação

| Marco | C++ Release | Godot |
|---|---:|---:|
| Referência 0.14.1 antes de editar | 128/128 | 13/13 |
| Correção hidráulica | 27/27 testes filtrados | 5 capturas de referência |
| Depois do primeiro paralelismo | 132/132 | — |
| Versão final | 139/139 | 14/14 |

- [Hidrologia](../tests/water_tests.cpp). Lago e oceano em repouso, declive, barreira, transbordamento, inversão volume-cota, passagens simétricas, convergência, saída limitada, evaporação, infiltração, transporte de matéria e conservação. Na tempestade controlada o passo adaptativo reproduziu os dois meios-passos. Contra a referência de 2,5 s a diferença após 10 s foi de 0,00749% na massa superficial e 0,07754 K. O choque de pressão reproduziu dois passos de 2,5 s nas massas e energias por coluna.
- [Determinismo](../tests/consolidation_tests.cpp). Em 1.024², o avanço por lotes com quatro participantes e a referência serial tick a tick produziram estados iguais de água e clima, energia total do ar e balanço solar depois de 7.200 ticks. Os seis multiplicadores passaram nas três seeds em 24 × 16, após 12.000 ticks. A escala real foi verificada em janelas de 1 ms sem saturação. Os testes cobrem prioridades, cancelamento, reagendamento, ordem de empate, persistência, consumo único de sinais e retomada até o tick exato.
- [Turbo](../tests/turbo_smoke.gd). Data inválida, início em pausa, parada no tick 36.180, retomada, interrupção e volta ao mapa. Também foram verificados Esc, cópia, falha de gravação, backup, salvamento automático durante execução e restauração em pastas de teste isoladas. Migração de amostras 0.7 a 0.14.1. O aviso local de leitura de certificados do Windows nos testes sem janela não afetou as operações offline.
- [Ano controlado](audit142-year.txt). 365 dias em 8 × 8, seed 590, 1.892.160.000 ticks, entradas de teste de água e nitrato existentes. Consolidação climática no dia 360. Os valores publicados nos marcos mensais coincidem com os de [0.14.1](audit141-year.txt). Tempo medido de 22,17 s contra 79,00 s na rodada anterior, com cargas externas diferentes. Este cenário não representa o custo do mapa padrão.
- **Dia completo**. Sem Godot, 5.184.000 ticks, 990,99 s reais, 87,19× e 5231,14 ticks/s. Resíduos relativos finais de 6,174e-18 no inventário de água e 1,621e-16 no balanço térmico do ar e da água. Ao encerrar havia 54315 bacias adormecidas, 1099 estáveis, 55681 ativas e 21331 críticas. A CPU média do processo foi 157,81% e o pico residente foi 647,08 MiB, incluindo geração. O tempo de avanço exclui geração e conferências. O coletor inicialmente não confirmou a saída do processo no Windows. O registro nativo inclui o tick final correto, as quatro chamadas dos biomas e a linha de conclusão emitida após a validação dos inventários, sem erro do núcleo. O coletor corrigido verifica esses dados finais e foi revalidado em ensaios curtos. O ensaio longo rodou com compilação e validações concorrentes, antes do último cache de cotas e do ajuste dos contatos térmicos ativos. Não havia regiões térmicas de laboratório neste ensaio. Use os ensaios curtos da compilação final para comparar desempenho isolado.

## Comparação do núcleo

O perfil inicial da correção mostrou 2.485 ms em preparação e transporte, 1.644 ms em trocas atmosféricas e verticais e 357 ms em solo, em 60 janelas. Depois de dividir as colunas e propostas de fluxo, as mesmas janelas levaram 3,87 s no total com quatro participantes e 4,97 s com um. A redução mantém ordem fixa. A tabela usa medianas de duas rodadas isoladas com 600 segundos simulados e geração excluída. A segunda inverteu a ordem dos executáveis. Na ordem das linhas, os tempos de avanço foram 13,09 / 10,11 / 5,93 e 10,87 / 9,50 / 7,35 segundos. O processo da versão 0.14.2 registrou, respectivamente, 94,93% com 646,90 MiB e 117,78% com 646,92 MiB em CPU média e pico de RAM nos modos serial e paralelo, incluindo a preparação do mundo.

| Versão | Tempo real s | Ticks/s | Aceleração × | Água ms | Ar ms | Clima ms |
|---|---:|---:|---:|---:|---:|---:|
| 0.14.1 serial | 11,98 | 3030,92 | 50,52 | 10809,14 | 255,88 | 901,00 |
| 0.14.2 serial por tick | 9,81 | 3674,86 | 61,25 | 8661,42 | 272,78 | 857,43 |
| 0.14.2 paralela por lotes | 6,64 | 5484,62 | 91,41 | 5659,16 | 227,77 | 751,92 |

A compilação final obteve 47,6% de redução no tempo da hidrologia contra 0.14.1 nestas duas comparações. Em outra sessão a 0.14.1 havia completado os mesmos 600 segundos em 4,65 s. A variação da máquina é grande o suficiente para impedir a generalização desse percentual. Aos 600 s, o desvio absoluto médio da cota oceânica ponderado pela área foi 0,0079 m, com 4000 m² acima de 1 m em valor absoluto. Os dados de 0.14.1 vieram do executável preservado antes das mudanças. Os inventários e as áreas divulgados da referência e da execução paralela de 0.14.2 coincidem. A referência serial usa as mesmas correções físicas. A comparação entre versões inclui mudanças no escoamento.

## Interface e Turbo

Windows x64, Core i5-1235U, Iris Xe, Godot 4.8 em OpenGL, 1.152 × 768, limite exclusivo de teste de 120 FPS e VSync desligada. Câmera parada, zoom 12, vegetação, quatro regiões térmicas, mesmo mundo em sequência. Duas rodadas depois do ensaio diário. Aquecimento de 0,8 s por velocidade e coleta de 7 s, exceto 1× com 12 s. Medianas, salvo pico de RAM e máximos indicados. CPU de 100% por núcleo lógico. No Turbo os quadros são da interface com o mapa suspenso. A coluna de velocidade mostra os segundos simulados por segundo real.

| Botão | FPS | 1% low | Ticks/s | Real × | CPU % | RAM MiB | Pico MiB |
|---|---:|---:|---:|---:|---:|---:|---:|
| 1× | 120,01 | 114,55 | 3598,13 | 59,97 | 123,34 | 792,58 | 887,52 |
| 2× | 120,27 | 112,50 | 6790,42 | 113,17 | 190,42 | 789,09 | 887,52 |
| 4× | 120,15 | 114,75 | 7551,69 | 125,86 | 182,44 | 788,68 | 887,52 |
| 10× | 120,27 | 110,83 | 7215,89 | 120,26 | 192,17 | 789,56 | 887,52 |
| 50× | 120,15 | 114,84 | 6925,69 | 115,43 | 193,07 | 790,00 | 887,52 |
| 100× | 120,27 | 113,61 | 6996,77 | 116,61 | 183,76 | 789,83 | 887,52 |
| Turbo | 120,26 | 114,76 | 7080,40 | 118,01 | 178,99 | 813,64 | 887,52 |

O limite de 3 GB foi atendido nas medições. Na [rodada gráfica anterior](velocidades-141.csv), 100× pedia 100 segundos simulados por segundo e alcançou 98,65× com 120,27 FPS e pico de 886,74 MiB. Agora o mesmo botão pede 6.000×. A fila admite até 600 ticks e a interface mostra a aceleração entregue. O melhor ritmo entre os botões numerados foi 125,86×. O Turbo alcançou 118,01×. A pausa levou no máximo 53,26 ms nas duas rodadas.

O Turbo entregou 129,47× e 106,54× nas duas coletas. O melhor botão variou com o trecho da trajetória e a carga da máquina. Suspender o mapa não produziu vantagem consistente sobre o modo gráfico. Em Turbo a hidrologia respondeu por 70,7% da soma instrumentada, contra cerca de 81% no ensaio anterior a 100×. A prioridade de otimização continua sendo o custo físico por janela. A câmera não afeta a evolução dos estados.

### Tempo acumulado por sistema em ms

| Botão | Mecânica | Sol | Térmica | Química | Ar | Água | Clima | Solo* | Biomas |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1× | 0,398 | 585,703 | 505,507 | 0,211 | 202,835 | 4550,307 | 488,740 | 6,415 | 0,000 |
| 2× | 0,153 | 633,238 | 497,758 | 0,151 | 214,604 | 4814,485 | 545,810 | 7,325 | 0,000 |
| 4× | 0,138 | 668,386 | 515,660 | 0,136 | 213,470 | 4943,831 | 570,280 | 6,105 | 0,000 |
| 10× | 0,153 | 668,595 | 527,085 | 0,149 | 218,145 | 4916,152 | 571,184 | 6,669 | 0,000 |
| 50× | 0,151 | 665,175 | 528,318 | 0,162 | 218,295 | 4923,602 | 570,241 | 8,274 | 0,000 |
| 100× | 0,152 | 680,622 | 534,508 | 0,160 | 219,317 | 4885,043 | 563,897 | 8,467 | 0,000 |
| Turbo | 0,165 | 698,329 | 546,900 | 0,144 | 223,878 | 4971,186 | 589,816 | 6,618 | 0,000 |

*Solo é a duração da última rotina de equilíbrio e deposição, já contida em Água. As janelas executaram quantidades diferentes de ticks. Não ocorreu reclassificação de biomas nestas janelas curtas. As quatro chamadas do ensaio de um dia levaram 133,17 ms no total.

### Estado das bacias e resposta da interface

| Botão | Adormecidas | Estáveis | Ativas | Críticas | Pausa máx. ms | Fila máx. observada |
|---|---:|---:|---:|---:|---:|---:|
| 1× | 57585 | 324 | 52201 | 22316 | 0,14 | 276 |
| 2× | 56706 | 311 | 59466 | 15943 | 28,55 | 600 |
| 4× | 56328 | 301 | 62528 | 13269 | 53,26 | 600 |
| 10× | 56121 | 320 | 64018 | 11967 | 29,21 | 600 |
| 50× | 55965 | 316 | 64891 | 11254 | 40,78 | 600 |
| 100× | 55851 | 328 | 65587 | 10660 | 16,89 | 600 |
| Turbo | 55757 | 308 | 66148 | 10213 | 36,33 | 0 |

Contagens ao fim de cada etapa na segunda rodada. As amostras de CPU, as duas rodadas e os números de chamadas estão no [CSV](velocidades-142.csv). O código 0 identifica o Turbo. [Captura do painel durante a execução](etapa14-2/turbo.png).

## Projeções lineares

Estimativas de tempo real se o ritmo medido se mantivesse. Mês de 30 dias, ano de 365,2422 dias. A primeira linha inclui o ensaio diário medido. Os demais valores são extrapolações. Mudanças sazonais, áreas molhadas, carga de outros processos, salvamentos e novos sistemas podem alterar o custo.

| Referência | 1 dia | 1 mês | 1 ano | 100 anos | 1.000 anos |
|---|---:|---:|---:|---:|---:|
| Núcleo, dia completo | 16,5 min | 8,3 h | 4,2 dias | 1,15 anos | 11,47 anos |
| Núcleo, janela final de 600 s | 15,8 min | 7,9 h | 4,0 dias | 1,09 anos | 10,94 anos |
| Godot, 1× | 24,0 min | 12,0 h | 6,1 dias | 1,67 anos | 16,68 anos |
| Godot, 100× | 12,3 min | 6,2 h | 3,1 dias | 313,2 dias | 8,58 anos |
| Godot, Turbo | 12,2 min | 6,1 h | 3,1 dias | 309,5 dias | 8,47 anos |

As metas experimentais de 10 s, 1 s e 0,1 s por dia exigem 8.640×, 86.400× e 864.000×. Contra o ensaio nativo de curta duração, os fatores adicionais necessários seriam 94,5×, 945,2×, 9451,9×, respectivamente. A etapa não atingiu esses patamares. Os principais trabalhos restantes são substituir a visita a todas as ligações por uma fronteira de fluxos com validação de conservação, revisar os extremos nas bacias menores e validar aproximações em janelas mais longas. Não foram introduzidos organismos ou novos nutrientes.
