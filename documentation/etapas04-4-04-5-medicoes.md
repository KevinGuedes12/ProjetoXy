# Validação das etapas 04.4 e 04.5

Medição de 11 de dezembro de 2026, no Windows x64, com Intel Core i5-1235U, GCC 15.2.0, Godot 4.8 e Intel Iris Xe em OpenGL 3.3. O núcleo foi compilado com o preset `core-release` e a extensão com `release`. [Arquitetura, equações, modelos de contato e instruções técnicas](mecanica.md)

## Arquivos

| Área | Arquivos |
|---|---|
| Matemática e mecânica | Novos `engine/mathematics/vector3.hpp`, `engine/physics/constants.hpp`, `engine/physics/mechanics.hpp` e `.cpp`, `engine/physics/terrain.hpp` e `.cpp`. |
| Relógio e scheduler | Novos `engine/simulation/clock.hpp` e `.cpp`, `scheduler.hpp` e `.cpp`, `simulation.hpp` e `.cpp`, `realtime.hpp` e `.cpp`. |
| Integração e laboratório | Alterados `integration/godot/xy_world.cpp`, `game/xy.gdextension`, `game/project.godot`, `game/scenes/world.tscn` e `game/scripts/world_view.gd`. Novos `game/scripts/physics_lab.gd` e `game/rendering/experiment_view.gd`, com seus respectivos UIDs. |
| Build, testes e benchmarks | Alterados `CMakeLists.txt` e `tests/measure_game.ps1`. Novos `tests/physics_tests.cpp`, `tests/physics_smoke.gd` e `benchmarks/physics_benchmarks.cpp`. |
| Documentação | Atualizado `README.md`. Novos `documentation/mecanica.md` e este relatório. |

## Testes científicos e de integração

A compilação de referência passou nos 32 testes existentes. A compilação final passou em **45 de 45 testes GoogleTest**. Os 13 novos testes cobrem tempo, pausa, retomada, velocidade, fila de sobrecarga, restauração do estado temporal, ordem do scheduler, cálculos físicos, interpolação entre chunks, inércia, forças, contato, atrito, limites, energia e o driver monotônico sem Godot.

| Ensaio analítico | Resultado |
|---|---:|
| Força de 10 kg a 5 m/s² | 50 N |
| Peso de 80 kg | 784,8 N |
| Cinética de 10 kg a 5 m/s | 125 J |
| Potencial de 10 kg a 20 m da referência | 1.962 J |
| Momento de 10 kg a 5 m/s | 50 kg·m/s |

Na queda de 100 m, durante 2 s, o valor analítico é 80,38 m e −19,62 m/s. O erro vertical é de primeira ordem, com fator dois entre os passos testados. O teste compara a velocidade e a altura prevista pelo método com tolerância de 10⁻¹¹ para os valores em SI, e o desvio em energia com tolerância de 10⁻⁸ J. O erro em energia neste ensaio de 10 kg decorre da integração. O diagnóstico de dissipação física permaneceu em 0 J.

| Frequência | Altura final | Velocidade Z | Erro de altura | Desvio em energia mecânica |
|---:|---:|---:|---:|---:|
| 60 Hz | 80,21650 m | −19,62 m/s | −0,16350 m | −16,03935 J |
| 120 Hz | 80,29825 m | −19,62 m/s | −0,08175 m | −8,019675 J |

Nos nove ensaios gráficos, todas as combinações de 30, 60 e 144 FPS com 1×, 5× e 10× deram as mesmas posições, velocidades e energia após 120 ticks. O ensaio gráfico variou a câmera durante as execuções. O mesmo script em modo headless produziu a mesma saída nas três velocidades. O GoogleTest também comparou a execução em intervalos artificiais de 30/60/144 Hz com a execução C++ sem interface. Pausar, avançar um tick, introduzir, inspecionar, aplicar força, remover e limpar corpos foram exercitados no Godot. O teste de regressão headless anterior passou.

As seis assinaturas do gerador permaneceram idênticas à versão 0.4.0. O ensaio cobriu as seeds `17`, `425729344589` e `18446744073709551615` em 96 × 96 integralmente e em 4.096 × 4.096 por amostragem de passo 7. A inspeção da célula e da coluna usada pelo laboratório também produziu os mesmos valores antes e depois dos experimentos. [Metodologia e base anterior](etapa04-medicoes.md)

## Benchmarks do núcleo

Médias de três repetições do Google Benchmark, compiladas em Release. As consultas usam o terreno real pré-gerado de 256 × 256. O cenário em voo executa o integrador sem contato, com gravidade zero. O de contato começa com corpos apoiados, com gravidade padrão. As taxas abaixo são a capacidade de processamento do benchmark isolado. O relógio do jogo mede a evolução real separadamente.

| Operação | Tempo de parede | Tempo de CPU |
|---|---:|---:|
| Tick vazio manual, com cronômetro | 66,8 ns | 64,5 ns |
| Despacho do scheduler | 2,53 ns | 2,53 ns |
| Consultar altitude interpolada | 130 ns | 129 ns |
| Consultar inclinação e normal | 205 ns | 202 ns |
| Acumular força para um corpo | 2,90 ns | 2,91 ns |

| Corpos ativos | Voo por tick | Contato por tick | CPU do contato por tick | Capacidade de contato |
|---:|---:|---:|---:|---:|
| 1 | 0,180 µs | 0,225 µs | 0,225 µs | 4.445.270 ticks/s |
| 100 | 16,9 µs | 23,2 µs | 23,3 µs | 42.982 ticks/s |
| 1.000 | 170 µs | 230 µs | 231 µs | 4.327 ticks/s |
| 10.000 | 1,802 ms | 2,338 ms | 2,344 ms | 427 ticks/s |

A estrutura `Body` ocupa 208 bytes nessa compilação. São 1,98 MiB de dados lógicos para 10.000 corpos, excluindo a capacidade ociosa do vetor, registro e apresentação. Os pontos experimentais permitem medir o custo da mecânica desta etapa.

## Comparação da geração

O benchmark inclui gerar e liberar o mesmo mundo de 4.096 × 4.096 na seed `425729344589`. A linha de 0.4.0 usa o ensaio histórico de três iterações. A linha de 0.5.0 usa a média de três rodadas de três iterações. Os tempos são observações da máquina nessas rodadas. O tamanho persistente e as assinaturas são idênticos.

| Versão | Geração, tempo de parede | Geração, tempo de CPU | Camadas persistentes |
|---|---:|---:|---:|
| 0.4.0 | 4,330 s | 4,260 s | 228,27 MiB |
| 0.5.0 | 3,970 s | 3,951 s | 228,27 MiB |

## Jogo em Release

O processo foi medido a 1.152 × 768, com sincronização vertical desativada e limite de 120 FPS no ensaio de carga. Cada população foi estabilizada antes da janela de 1,6 s. A fila trazida pelo ensaio anterior foi processada com o laboratório vazio antes de introduzir a população seguinte. Os tempos de física são médias das leituras do medidor nativo. A CPU do processo usa 100% para o equivalente a um núcleo lógico.

| Corpos | Alvo | FPS | Ticks/s medidos | Velocidade efetiva | Física por tick | Render CPU / GPU | RAM residente média | CPU do processo |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1× | 120,0 | 60,33 | 1,01× | 0,004 ms | 0,54 / 2,30 ms | 494,69 MiB | 21,0% |
| 100 | 1× | 120,1 | 59,72 | 1,00× | 0,042 ms | 0,75 / 2,33 ms | 470,93 MiB | 23,1% |
| 1.000 | 1× | 120,1 | 59,72 | 1,00× | 0,298 ms | 0,65 / 2,75 ms | 468,78 MiB | 23,7% |
| 10.000 | 1× | 120,0 | 59,71 | 1,00× | 2,797 ms | 1,59 / 3,92 ms | 486,41 MiB | 46,8% |
| 10.000 | 10× | 106,6 | 246,86 | 4,11× | 3,020 ms | 1,75 / 3,35 ms | 475,97 MiB | 94,4% |

As quatro populações a 1× terminaram sem fila. Com 10.000 corpos a 10×, a fila terminou com 801 ticks pendentes, sinalizados pelo relógio. Na primeira rodada de estresse, lotes de até 16 ticks mantinham o estado bloqueado por mais tempo e o ensaio registrou 54,3 FPS. O lote interativo foi reduzido a 4 ticks para favorecer a leitura da interface sob carga. A redução da taxa efetiva no estresse decorre da capacidade dos sistemas executados.

O processo atingiu **584,89 MiB de pico residente** e **494,00 MiB de memória privada máxima amostrada**. A geração no jogo levou 4,494 s. Na rodada gráfica histórica, a versão 0.4.0 também chegou ao limite de 120 FPS e registrou pico de 822,78 MiB, com sequência de câmera diferente e três regenerações consecutivas. Os picos descrevem as cargas específicas de cada ensaio. [Medições gráficas da versão 0.4.0](etapa04-medicoes.md)

## Execução e evidências

As instruções de compilação, abertura e uso estão no [README](../README.md). As capturas mostram os controles do laboratório e a inspeção de um corpo durante uma queda pausada.

- `build/physics-game-benchmark/laboratorio-controles.png` e `laboratorio-inspecao.png`
- `build/physics-game-benchmark/godot.log` e `process.csv`
- `build/physics-headless.log`, `physics-regression-headless.log` e `physics-ctest.log`
- `build/physics-benchmark.json` e `physics-generation-benchmark.json`
- `build/etapa04-signatures.txt` e `etapa045-signatures.txt`

O perfil isolado do Windows emitiu um aviso de acesso ao repositório de certificados durante a inicialização do Godot. Os testes locais sem interface concluíram e a rodada gráfica no perfil normal carregou a Iris Xe. A DLL versionada de 0.5 usa um caminho próprio para permitir a substituição da versão em disco enquanto uma sessão anterior ainda estiver aberta.

Os limites físicos e as pendências da hidrologia estão descritos na [documentação da mecânica](mecanica.md).
