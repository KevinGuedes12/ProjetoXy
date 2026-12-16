# Etapa 07 · validação da persistência

A versão **0.7.0** entrega o catálogo local de universos, salvamento versionado, carregamento em pausa, autosave, backups e opções de recuperação. A geografia fica armazenada explicitamente. O fluxo de publicação usa uma revisão binária nova e um commit SQLite separado. [Arquitetura, esquema, formato, procedimentos e limites](persistencia.md)

## Arquivos

| Área | Arquivos |
|---|---|
| Persistência C++ | Criados engine/persistence/archive.hpp e .cpp, snapshot.hpp e .cpp e repository.hpp e .cpp. |
| Núcleo | Modificados engine/world/terrain/world.hpp e .cpp, engine/simulation/clock.hpp, simulation.hpp e .cpp, realtime.hpp e .cpp, engine/physics/mechanics.hpp, heat_transfer.hpp e thermodynamics.hpp. |
| Godot | Criados game/scenes/universes.tscn e game/scripts/universe_menu.gd e seu UID. Modificados integration/godot/xy_world.cpp, game/project.godot, game/xy.gdextension, game/scripts/world_view.gd e thermal_lab.gd. |
| Build e validação | Modificados CMakeLists.txt, vcpkg.json, .gitignore e tests/measure_game.ps1. Criados tests/persistence_tests.cpp, tests/persistence_smoke.gd e benchmarks/persistence_benchmarks.cpp. |
| Documentação | Atualizado README.md. Criados documentation/persistencia.md e este relatório. |

## Instalação e base anterior

Os **57 testes da versão anterior** passaram antes das alterações. O vcpkg instalado foi reaproveitado com MinGW/GCC e o triplet x64-mingw-static. O manifesto adiciona SQLite e Zstandard e lista o Eigen, que já fazia parte do ambiente preparado. A primeira tentativa no perfil restrito do Windows encontrou bloqueio de rede após o vcpkg remover entradas que recalculou. A instalação seguinte restaurou GoogleTest, Google Benchmark e Eigen e compilou SQLite **3.53.4** e Zstandard **1.5.7**, a partir das fontes oficiais dos ports fixados. As bibliotecas foram testadas no núcleo e na GDExtension.

## Testes e continuidade

**64 de 64 testes GoogleTest** passam no build independente do Godot. As novas verificações incluem criação e reabertura de banco, esquema incompatível, diretórios separados para cópias, nomes parametrizados, arquivamento, seed máxima, quadros inválidos, restauração de relógio, limites numéricos, falhas simuladas de escrita e permissão, retenção e recuperação de backup.

O teste determinístico comparou uma execução contínua de **10.000 ticks** com outra salva no tick **5.000**, carregada em uma nova instância e avançada por outros **5.000 ticks**. O checksum do arquivo final completo coincidiu. A comparação incluiu massas, energias, potenciais, forças pendentes, regiões, posições, velocidades, IDs, eventos e balanceamentos. Ela também verificou uma mistura de gelo e água e sua continuação térmica. Os fluxos aleatórios do gerador estão ligados à seed e à versão do gerador. A geração e a geologia do mundo salvo foram comparadas por assinatura e inventário após a leitura.

As seis assinaturas da geração coincidiram entre as Etapas 06 e 07 em três seeds, incluindo a seed máxima, em mundos pequenos e no mundo padrão amostrado. Os ensaios headless de mecânica e termodinâmica da versão anterior também passaram com a GDExtension atual.

A validação de interrupção inclui saída abrupta real do processo de teste no Windows imediatamente após a publicação do arquivo e após o commit do SQLite. O primeiro caso preservou a revisão anterior como corrente. O segundo preservou a nova. Falta de espaço e acesso negado foram simulados por injeção de erro. Também foi usada uma falha real de transação SQLite provocada por uma regra de teste. A integridade de um arquivo corrompido e a restauração de um backup foram exercitadas em um repositório temporário.

## Google Benchmark · Release

Média de duas iterações por combinação, no Windows com Intel Core i5-1235U. O estado de teste usa a seed 425729344589 e uma simulação inicial. Os tempos globais incluem o protocolo de publicação e a leitura completa com materialização de estatísticas derivadas. Os tempos de leitura e escrita de fluxo incluem I/O de biblioteca, enquanto sincronização, verificação e custo de reconstrução aparecem nos tempos globais.

| Mundo | Nível | Dados crus | Arquivo | Razão cru/arquivo | Salvar | Carregar |
|---|---:|---:|---:|---:|---:|---:|
| 96 × 96 | 1 | 129.801 B | 49.877 B | 2,60× | 17,99 ms | 6,43 ms |
| 96 × 96 | 3 | 129.801 B | 48.510 B | 2,68× | 16,31 ms | 6,64 ms |
| 96 × 96 | 6 | 129.801 B | 46.708 B | 2,78× | 21,43 ms | 6,16 ms |
| 4.096 × 4.096 | 1 | 224,25 MiB | 99,93 MiB | 2,24× | 1,388 s | 1,052 s |
| 4.096 × 4.096 | 3 | 224,25 MiB | 92,34 MiB | 2,43× | 1,450 s | 0,946 s |

No mundo padrão e nível 3, as médias foram **333 ms** para serialização e checksums, **489 ms** para compressão, **23 ms** de escrita de fluxo e **485 ms** para verificação. Na leitura, foram **17 ms** de entrada de fluxo, **159 ms** para descompressão e **515 ms** de desserialização e checksums antes da reconstrução estatística. O tempo de CPU reportado pelo Google Benchmark para o ciclo completo foi **2,297 s**. O nível 3 reduziu cerca de 7,59 MiB por revisão em relação ao nível 1 nesse cenário.

## Godot com a Iris Xe

O ensaio gráfico usou OpenGL, 1.152 × 768, limite de 120 FPS e sincronização vertical desativada. Criou um mundo padrão com a seed 18446744073709551615, introduziu um corpo, uma mistura de gelo e água, uma fonte de potência e uma região térmica. A geração levou **4,291 s** e o ciclo de geração, primeiro salvamento e abertura do mundo levou **6,138 s**.

| Revisão ou fase | Resultado |
|---|---|
| Inicial | 88,78 MiB armazenados de 224,25 MiB crus |
| Manual com estado físico | 88,82 MiB de 224,60 MiB crus, razão aproximada de 2,53× e **1,625 s** até a conclusão mostrada pelo jogo |
| Autosave | 88,86 MiB. O ensaio abreviou a espera configurada para 2 s; a fase de gravação observada durou **2,234 s** |
| Renderização e ticks | **120,31 FPS** antes do autosave e **116,83 FPS** durante o autosave, com **59,98 ticks/s** durante a escrita |
| Carregamento da revisão anterior | **1,123 s**, com a simulação restaurada em pausa no tick salvo |

No autosave, a RAM residente média foi de **530,54 MiB** e a CPU média foi de **126% de um núcleo lógico**, incluindo a thread de persistência e o resto do jogo. Antes do autosave a CPU foi de 27,6%. O maior uso observado foi no carregamento, enquanto o jogo ainda mantinha o mundo anterior disponível. O pico residente foi de **754,12 MiB** e a memória privada máxima amostrada foi de **675,72 MiB**. A versão 0.6 também alcançou o limite de 120 FPS no teste gráfico a 1×. Seus números de RAM vieram de um ensaio térmico com regeneração. [Medições da Etapa 06](etapa06-medicoes.md)

Na validação gráfica, a revisão automática de teste foi corrompida depois de publicada. A interface reportou divergência de checksum, manteve as revisões disponíveis e permitiu abrir a revisão manual anterior. O corpo, a geografia, o tick, a meia fusão, a potência configurada e a região térmica foram recuperados. O reservatório voltou a aparecer na seleção do laboratório. Os testes destrutivos usaram diretórios de ensaio isolados.

## Reprodução e evidências

[Instruções de execução e instalação](../README.md) · [Protocolos de publicação, backup e recuperação](persistencia.md)

- [Menu inicial](../build/persistence-game-benchmark/menu-inicial.png), [catalogação de universos](../build/persistence-game-benchmark/universos-salvos.png) e [recuperação pelo menu de revisões](../build/persistence-game-benchmark/revisoes-e-backups.png).
- build/persistence-ctest.log, build/persistence-headless.log, build/persistence-regression-mechanics.log e build/persistence-regression-thermal.log.
- build/etapa06-signatures.txt e build/etapa07-signatures.txt.
- build/persistence-benchmark.json, build/persistence-game-benchmark/godot.log e build/persistence-game-benchmark/process.csv.
