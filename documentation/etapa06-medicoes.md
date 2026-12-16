# Etapa 06 · validação e medições

A versão **0.6.0** adiciona redes térmicas esparsas, condução, entalpia e fases da água, conservação de matéria, diagnósticos de energia e controles para o laboratório. Temperatura, energia, pressão de referência, propriedades do catálogo, condições de contorno e contratos de integração estão descritos na documentação científica. [Modelo e referências técnicas](termodinamica.md)

## Arquivos

| Área | Arquivos criados ou modificados |
|---|---|
| Catálogo e estado térmico | Criados `engine/materials/water_thermal.hpp`, `engine/physics/thermal_state.hpp` e `.cpp`. Modificados `engine/materials/material_catalog.hpp` e `.cpp`. |
| Condução e regiões | Criados `engine/physics/heat_transfer.hpp` e `.cpp`, `engine/physics/thermodynamics.hpp` e `.cpp`. Modificado `engine/world/terrain/world.hpp` para consultar a estimativa ambiental existente. |
| Scheduler e mecânica | Modificados `engine/simulation/simulation.hpp` e `.cpp`, `engine/simulation/realtime.hpp` e `.cpp` e `engine/physics/mechanics.hpp`. |
| Godot | Criados `game/scripts/thermal_lab.gd` e `game/rendering/thermal_plot.gd` e respectivos UIDs. Modificados `integration/godot/xy_world.cpp`, `game/xy.gdextension`, `game/project.godot`, `game/scenes/world.tscn`, `game/scripts/physics_lab.gd`, `game/scripts/world_view.gd`, `game/rendering/terrain_view.gd`, `game/rendering/geography.gdshader` e `game/rendering/experiment_view.gd`. |
| Testes, build e medição | Criados `tests/thermal_tests.cpp`, `tests/thermal_smoke.gd` e `benchmarks/thermal_benchmarks.cpp`. Modificados `tests/measure_game.ps1` e `CMakeLists.txt`. |
| Documentação | Criados `documentation/termodinamica.md` e este relatório. Atualizado o `README.md`. |

## Validação científica

A base anterior passou nos **45 testes C++** antes da alteração. O build Release final do núcleo passou nos **57 testes**, incluindo os 12 térmicos. Os testes cubrem conversões, unidades, estabilidade sob rigidez, conservação, mistura, potência, limites do modelo, ausência de duplicação entre entalpia e calor sensível, ordem de contatos, pausa, relógio, adaptação do terreno e execução sem Godot.

| Caso | Resultado |
|---|---|
| A · 41.800 J em 1 kg de água a 20 °C | 30 °C |
| B · 333.500 J em 1 kg de gelo a 0 °C | 1 kg de líquido a 0 °C |
| C · 166.750 J em 1 kg de gelo a 0 °C | 0,5 kg de gelo e 0,5 kg de líquido a 0 °C |
| D · 2.257.000 J em 1 kg de água a 100 °C | 1 kg de vapor a 100 °C sob pressão de referência |
| E · 1 kg de água a 80 °C e 1 kg a 20 °C | Convergência para 50 °C, com tolerância de 10⁻⁸ °C ao fim do ensaio |
| F · 100 kg iniciais, transferência interna de 30 kg, entrada de 5 kg e saída de 2 kg | 103 kg |
| G · 10.000 J iniciais, 2.000 J recebidos e 500 J removidos | 11.500 J com tolerância de 10⁻⁹ J |

O ciclo de aquecimento e resfriamento retornou à massa e à entalpia inicial do gelo. O teste de ebulição parcial obteve 7 kg de líquido e 3 kg de vapor de um total de 10 kg. O caso de condução com dois sólidos e resistência em série coincidiu com a solução exponencial dentro de 10⁻⁸ J ao comparar passos de 1 e 0,25 s. O declive energético da mecânica em queda livre continua identificado como erro do integrador, nesta condição −16,03935 J para 10 kg em dois segundos.

As seis assinaturas geográficas de `build/etapa06-signatures.txt` coincidiram com `build/etapa045-signatures.txt`. A verificação usa três seeds e dois tamanhos, incluindo 4.096 × 4.096 por amostragem de passo sete. O teste regional também compara o inventário e a assinatura depois da ativação e da evolução térmica. O Godot testa a leitura da célula, os cinco novos mapas e a regeneração com descarte seguro do estado térmico anterior. Os ensaios anteriores de geografia, matéria e mecânica passaram em modo headless com a extensão atual.

O erro de triangulação das setas do laboratório foi reproduzido com coordenadas absolutas e zoom elevado. Nesta versão, os três vértices são passados ao triangulador em coordenadas locais, e o Godot desloca a ponta pronta até a posição desenhada.

## Determinismo térmico no Godot

Com a mesma condição inicial e após 180 ticks do universo, o ensaio de condução completou três passos térmicos. Os limites gráficos de 30, 60 e 144 FPS, combinados com velocidades de 1×, 5× e 10×, produziram a mesma leitura. O teste headless também reproduziu essa leitura nas três velocidades. O reservatório A chegou a **351,899293626955 K** e B a **294,400706373045 K**, com **5.227,9526393265 J** conduzidos de A para B e **1.085.000 J** de entalpia total. A inspeção regional confirmou condução durante a movimentação da câmera.

## Google Benchmark em Release

Medições em Windows x64 no Intel Core i5-1235U. Os microbenchmarks usam três repetições. A leitura de fase alterna regiões da curva de entalpia. O balanço faz um crédito e um débito por iteração. O scheduler inclui o despacho térmico e as leituras do cronômetro nativo em um passo vazio.

| Operação | Parede | CPU |
|---|---:|---:|
| Derivar temperatura e fase da água | 9,20 ns | 7,73 ns |
| Crédito e débito energéticos em um reservatório | 53,2 ns | 47,1 ns |
| Despacho térmico vazio no scheduler | 127 ns | 109 ns |

O ensaio de rede usa contatos em cadeia entre massas de 50 kg com temperaturas iniciais alternadas. O caso unitário executa uma fonte fraca sem contato. O caso de dois reservatórios mede a condução de uma única aresta. Os tempos representam um passo de 1 s simulado.

| Reservatórios | Arestas | Tempo de parede | Tempo de CPU | Capacidade dos buffers |
|---:|---:|---:|---:|---:|
| 1 | 0 | 0,053 µs | 0,048 µs | 56 B |
| 2 | 1 | 0,315 µs | 0,256 µs | 264 B |
| 100 | 99 | 17,1 µs | 14,4 µs | 18.904 B |
| 1.000 | 999 | 169 µs | 140 µs | 162.488 B |
| 10.000 | 9.999 | 1,665 ms | 1,571 ms | 2,16 MiB |
| 100.000 | 99.999 | 16,656 ms | 15,625 ms | 18,34 MiB |

O erro relativo registrado nas redes isoladas foi zero na resolução da agregação. A fonte fraca unitária apresentou aproximadamente **3,42 × 10⁻¹⁰** de erro relativo após as iterações do benchmark, por arredondamento acumulado nas somas de energia. Esses buffers são alocações adicionais do sistema térmico. A RAM residente total do jogo foi medida separadamente.

## Renderização, CPU e RAM

Ensaio Release com Godot 4.8, Intel Iris Xe, OpenGL 3.3, 1.152 × 768 e limite de 120 FPS. Os mapas foram medidos a 1×, após processar a fila deixada pelos ensaios acelerados. Cada janela durou pelo menos 2,3 s. O tempo de atualização é o do módulo térmico C++. A coluna de CPU do processo usa 100% para o equivalente a um núcleo lógico.

| Regiões | Reservatórios | FPS | Ticks/s do universo | Passo térmico | Buffers regionais | RAM residente média | CPU do processo |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1.633 | 120,03 | 59,80 | 0,337 ms | 0,43 MiB | 483,03 MiB | 30,3% |
| 4 | 7.584 | 120,05 | 60,24 | 0,651 ms | 2,36 MiB | 484,35 MiB | 26,2% |
| 16 | 28.568 | 120,17 | 59,87 | 4,146 ms | 8,76 MiB | 484,68 MiB | 37,0% |

Com 16 regiões, a condução acumulada durante o cenário foi de **1.838,08 J** e o resíduo energético agregado de cerca de **−1,60 × 10⁻⁵ J**. O resíduo de massa observado foi 0 kg. O pico residente antes da regeneração foi **594,91 MiB**. Durante a troca de mundo, com o anterior ainda residente, o pico foi **809,25 MiB**, com máximo amostrado de **710,70 MiB de memória privada**. A Etapa 04.4/04.5 também atingiu 120 FPS em sua carga a 1× e teve pico de 584,89 MiB durante um ensaio de mecânica sem troca de mundo. As fases e seus dados brutos permitem interpretar a comparação. [Medições da Etapa 04.4/04.5](etapas04-4-04-5-medicoes.md)

## Comparação da geração

Os ensaios usaram a seed `425729344589`. A geração no jogo gráfico final levou **9,003 s**. O Google Benchmark de núcleo completo, com três iterações, registrou **10,382 s de parede** e **9,130 s de CPU** na rodada da Etapa 06. O registro histórico de 0.5.0 havia medido 3,970 s de parede e 3,951 s de CPU. A diferença motivou uma medição na mesma sessão do Windows, alternando as DLLs originais de 0.5.0 e 0.6.0 em processos Godot headless. A função `create_world` e o cronômetro de geração eram os mesmos nos seis processos.

| DLL | Rodadas da comparação direta | Média | Camadas persistentes |
|---|---|---:|---:|
| 0.5.0 | 8,112 / 9,391 / 9,895 s | 9,132 s | 228,27 MiB |
| 0.6.0 | 5,296 / 5,420 / 9,608 s | 6,775 s | 228,27 MiB |

A dispersão entre rodadas limita a comparação de latência. O ensaio direto e a regressão das assinaturas mostram o mesmo tamanho persistente e os mesmos dados de geração amostrados. O armazenamento térmico entra em cena quando o usuário ativa uma região.

## Reprodução e capturas

O [README](../README.md) mostra como compilar, abrir o jogo, ativar um chunk e executar os ensaios. Limitações e funcionalidades pendentes estão na seção de contratos da [documentação científica](termodinamica.md).

- Capturas de [mudança de fase](../build/thermal-game-benchmark/mudanca-de-fase.png), [mapa físico ativo](../build/thermal-game-benchmark/mapa-termico.png) e [gráfico de condução](../build/thermal-game-benchmark/conducao-grafico.png).
- `build/thermal-ctest.log`, `build/thermal-headless.log`, `build/thermal-game-benchmark/godot.log` e `build/thermal-game-benchmark/process.csv`.
- `build/thermal-regression-world.log` e `build/thermal-regression-physics.log`.
- `build/thermal-benchmark.json`, `build/thermal-generation-benchmark.json` e `build/thermal-paired-generation/results.csv`.

O teste das setas percorreu várias orientações a 18× de zoom no Godot gráfico. A validação exige um log livre de falhas de triangulação e de erros de script. O perfil isolado do Windows registrou um aviso de acesso ao repositório de certificados em ensaios headless; os ensaios são locais e concluíram.
