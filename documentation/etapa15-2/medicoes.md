# Etapa 15.2 · Validação e limites

[Guia, constantes e referências](../etapa15-2.md) · [Ensaios brutos](experimentos.txt) · [Suíte de testes](testes.txt) · [63 medições em TSV](desempenho.tsv) · [Mundos e controle sem células](universos.txt)

## Ensaios de bancada

As grandezas são saídas do simulador. Os [testes celulares](../../tests/cell_tests.cpp) partem, salvo indicação, de raio de 5 µm, temperatura de 298,15 K, 50 mM de NaCl e meio de 50 pL. O volume inicial é 0,523599 pL. Os tempos decorrem de passos de 0,25 s. O microscópio reúne também outros ensaios, por isso seu tempo acumulado pode diferir do tempo de uma célula.

| Pergunta | Observação |
|---|---|
| A água se equilibra? | Após 1 s, o meio isotônico manteve 0,523599 pL. Com sal externo a 30 ou 90 mM o volume foi a 0,529778 ou 0,511353 pL. O volume combinado foi conservado com tolerância de 10⁻²⁷ m³. |
| Há falha mecânica? | Com 100 mM internos e água sem sal fora, houve ruptura por tensão após 2 s. O meio recuperou o estoque e a bicamada uma vez. Sem osmólitos internos e com 180 mM externos, o teste também confirmou colapso por desidratação. |
| A membrana seleciona? | Ureia atravessou com difusão simples. Glicose permaneceu bloqueada até a via facilitada ser habilitada. |
| O potencial surge sem fonte? | Com 50 mM internos e 51 mM externos de NaCl, 2 mM internos de ureia igualaram as osmolaridades. Em 2 s, o potencial e a previsão de Nernst atingiram +0,508764 mV na precisão impressa. A tolerância foi 2 µV. |
| A bomba exige energia? | Sem ATP, nenhum Na⁺ foi bombeado. Após a dose, o passo consumiu 6,50278 amol de ATP, exportou a mesma quantidade de Na⁺ e formou ADP e Pi. Vm chegou a −195,799 mV. É um caso de teste concentrado, sem outras condutâncias de compensação. |
| O gradiente pode mover glicose? | O simporte moveu glicose contra seu gradiente usando Na⁺, com Vm passando para −97,3381 mV e sem gasto adicional de ATP. A combinação desfavorável foi bloqueada. |
| Há efeito tampão? | Com a mesma carga ácida, o pH foi 5,01998 sem fosfato e 7,19821 com o par fosfato. A resolução rápida foi comparada à bisseção original em 96 combinações de temperatura, teor e acidez, com tolerância de 10⁻⁹ em pH. |
| O crescimento consome matéria? | Sem DPPC livre, a incorporação falhou. Com uma dose de 10% da quantidade inicial, a área disponível aumentou 10% e o estoque livre zerou. O volume não aumenta sem entrada de água. |
| Há dano físico e químico? | A 321,745 K internos, o ensaio de 4 s mostrou membrana comprometida e degradação de 66,586 amol de DPPC. O choque térmico posterior rompeu a estrutura. A acidificação do meio também causou ruptura em ensaio independente. |
| A competição conserva recursos? | Dois compartimentos de 5 µm compartilharam um meio de 0,1 pL com 1 amol de glicose. Ambos receberam soluto. A soma das duas entradas com o remanescente ficou em 1 amol dentro de 10⁻³⁰ mol. |

Nos estados individuais impressos, o maior resíduo absoluto foi 2,99 × 10⁻²⁶ kg ou menos em massa, 3,31 × 10⁻²⁴ mol ou menos por elemento, 2,02 × 10⁻²³ C ou menos na carga e 3,39 × 10⁻²¹ J ou menos em energia. Os casos agregados usam tolerâncias proporcionais ao inventário. Esses números verificam consistência aritmética nas equações adotadas. Não certificam a fidelidade dos parâmetros a uma célula real.

## Continuidade e determinismo

Passaram os 177 testes C++ e os 19 roteiros Godot, incluindo os 165 testes e 18 roteiros da etapa anterior. O laboratório celular foi verificado tanto com renderização quanto em execução sem janela.

- A [revisão de 0.15.1](../../tests/fixtures/universe-0.15.1.bin) foi criada com o motor anterior, dois frascos e uma ligação energizada. Ela abriu sem entidades celulares e manteve a ligação. O novo medidor de trabalho externo registrou a transferência seguinte.
- No mesmo universo, coletas superficiais e dos poros retiraram a massa medida na origem. Os ensaios verificaram o estoque de nitrato, CO₂ e a ausência de glicose artificial, além da troca térmica com débito de sinal oposto. O balanço hídrico e químico permaneceu válido na gravação e na leitura.
- A cópia salva após 120 ticks foi recuperada. Mais 120 ticks por avanço manual na origem e por Turbo na cópia produziram inventários, fluxos, potencial por separação de cargas, ATP, posição, energia e estado hídrico coincidentes. O [bloco novo](../../engine/persistence/snapshot.cpp) contém os vínculos, dados de coleta, relógio, filas por meio, estados de ruptura, matéria, fluxos, trabalho e balanços.
- Com 640 entidades em 40 meios, a referência fixa de uma thread e a atualização adaptativa configurada para quatro threads coincidiram exatamente nos estoques individuais, fluxos e cargas separadas após repouso, perturbação e retomada. Essa prova é local à plataforma e às sequências exercitadas.
- O [roteiro do Godot](../../tests/cell_smoke.gd) abriu os três ensaios, alterou posição, aplicou doses, acompanhou ruptura e checou o estado físico antes e depois de alterar a câmera em pausa. Verificou a interface em 1152×768, 800×600 e 540×480, além da gravação e recuperação pelo menu. O modo sem janela do Godot registrou erro de acesso ao armazenamento de certificados do Windows. Os testes são locais.

## Medições de escala

[Programa de medição](../../benchmarks/cells.cpp) · [Matriz de execução](../../benchmarks/cells.ps1)

Windows x64, compilação Release, simulação sem renderização. Cada combinação roda em processo separado. Cada lote começa do mesmo estado e dura 16 passos, ou 4 s simulados. Repetem-se lotes até 0,12 s de atualização acumulada ou 5.000 lotes. Os maiores casos têm apenas um lote e são sensíveis à frequência da CPU e à atividade do sistema. As médias incluem o primeiro despacho das threads. Criação, auditoria, comandos de perturbação e gravação são externos ao cronômetro.

Os meios contêm até 32 células, cada uma de 5 µm. A bancada começa com 200 pL, 298,15 K e NaCl a 50 mM. As condições comparadas são as seguintes.

- **Estável** usa osmolaridades iguais, sem vias opcionais. No modo adaptativo, um meio sem mudança pode dormir após a primeira avaliação lenta.
- **Ativo** habilita os cinco mecanismos com capacidade 0,25. Cada entidade recebe 400 amol de ATP, 100 amol de cada fosfato e 1 fmol de ureia. A cada criação entram no meio 1 fmol de glicose e 10 fmol de Na⁺ com contraíon. O programa rejeita falha no balanço ou ausência de consumo de ATP na primeira célula.
- **Perturbado** começa em repouso. Na metade do lote, cada meio muda para 304 K e recebe 1 pmol de NaCl. O evento desperta os participantes.

### Tempo médio por passo em ms

Modo adaptativo com até quatro threads. Abaixo de 512 entidades ou com menos meios que threads, o motor usa uma única thread.

| Células | Estável | Ativo | Perturbado |
|---:|---:|---:|---:|
| 1 | 0,000117 | 0,003858 | 0,000510 |
| 100 | 0,0111 | 0,4065 | 0,0527 |
| 1.000 | 0,1045 | 1,6705 | 0,2919 |
| 10.000 | 0,6615 | 14,3001 | 1,8906 |
| 100.000 | 4,1310 | 146,9127 | 21,4763 |

### Carga ativa

| Células | ms por s simulado | Aceleração | RAM média / pico em MiB | B/célula estimados | CPU |
|---:|---:|---:|---:|---:|---:|
| 1 | 0,0154 | 64.802× | 7,07 / 7,07 | dominado pela inicialização | 104% |
| 100 | 1,626 | 615× | 7,18 / 7,20 | 2.251 | 88% |
| 1.000 | 6,682 | 149,7× | 8,17 / 8,38 | 1.267 | 327% |
| 10.000 | 57,200 | 17,48× | 15,35 / 16,70 | 881 | 300% |
| 100.000 | 587,651 | 1,70× | 79,07 / 88,88 | 756 | 350% |

A RAM média é a média do conjunto residente na criação e após cada metade. O pico é o máximo do processo Windows. Os bytes por célula dividem o acréscimo da média sobre o processo vazio pela população. Incluem os meios e o alocador. CPU representa tempo de usuário mais núcleo dividido pelo tempo real medido. 100% equivale a um processador lógico. A resolução desse contador é baixa para micromedições, especialmente uma entidade. A aceleração considera apenas o núcleo celular. A tabela completa conserva os números brutos para todas as quantidades de threads.

### Efeito de threads, repouso e mecanismos

| 100.000 células | Fixo, 1 thread | Adaptativo, 1 thread | Fixo, 4 threads | Adaptativo, 4 threads |
|---|---:|---:|---:|---:|
| Estável | 50,94 ms | 12,23 ms | 17,56 ms | 4,13 ms |
| Ativo | 353,36 ms | 368,70 ms | 144,59 ms | 146,91 ms |
| Perturbado | 57,32 ms | 43,45 ms | 23,72 ms | 21,48 ms |

Com 100 mil entidades ativas, quatro threads reduziram a duração adaptativa em aproximadamente 2,51× frente a uma. Nesse caso, suspender meios não trouxe ganho sobre o passo fixo. A maior economia adaptativa ocorreu em equilíbrio. Na [referência da 0.15.1](../etapa15-1/medicoes.md), os 156,120 ms mediam dois canais bioquímicos por frasco. A comparação numérica com a nova célula não é um teste de equivalência, já que as operações e a quantidade de threads diferem.

Com 10 mil entidades, uma thread e passo fixo, os cenários de difusão simples e facilitada, canal iônico e bomba com canal levaram 9,93, 23,54 e 32,47 ms por passo, respectivamente. São custos completos desses cenários. Seus tempos não devem ser somados como custos incrementais independentes.

### Impacto no universo

No teste integrado de 60 s simulados, mundo 256² em Turbo, as medianas de três execuções foram 1,36 ms com zero células, 98,11 ms com 100 e 483,83 ms com 1.000 ativas. Nos dois últimos casos foram 240 passos de transporte. Essa medição inclui a simulação do mapa e bancadas controladas. A coleta ambiental é testada separadamente.

O [controle sem atividade](../../benchmarks/bio_idle.cpp) avançou 432 mil ticks, 2 h simuladas, em mundo 256² de semente 425729344589. A referência 0.15.1, medida antes das mudanças, teve mediana de 159,340 ms em sete execuções. As três séries de sete da compilação final tiveram medianas de 159,743, 148,494 e 142,568 ms. A RAM residente mediana ficou em 9,80 e 9,79 MiB, respectivamente. Não se observou regressão relevante nesse cenário. A dispersão e a diferença de sessões impedem afirmar ganho geral.

## Parecer para 15.3

**É possível iniciar experimentos de metabolismo acoplado em pequena escala.** O próximo passo técnico é ligar a rede de reações ao volume e ao tampão celulares e testar competição entre vias por ATP, substratos e área de membrana. A bomba atual só consome o ATP fornecido. A célula não sustenta seu metabolismo.

Antes de populações extensas, convém medir perfis mais longos, reduzir o custo de resolver pH e dos limites eletroquímicos e testar muitas células em um único meio. A cerca de 147 ms por passo, a bancada ativa de 100 mil entidades deixa pouca margem para aceleração com o restante do universo. Ainda faltam calibração biofísica, transporte iônico multiespécie, titulação completa, permeabilidade por composição, ligação contínua de massa ao rio e ao aquífero e verificação experimental externa.

### Reprodução local

Execute no Prompt de Comando da raiz com o ambiente preparado. A matriz usa PowerShell 7.

~~~bat
call .tools\ambiente.cmd
cmake --build --preset core-release
cmake --build --preset release --target xy_integration
ctest --preset core-release --output-on-failure
build\core-release\xy_tests.exe --gtest_filter=Cell.*
build\core-release\xy_bio_idle.exe
pwsh.exe -NoProfile -File benchmarks\cells.ps1 -Output build\celulas.tsv
.tools\godot\Godot_v4.8-stable_win64_console.exe --headless --path game --script "%CD%\tests\cell_smoke.gd"
~~~
