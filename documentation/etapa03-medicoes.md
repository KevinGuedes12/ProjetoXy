# Relatório de validação da Etapa 03

Resultados obtidos em 10 de dezembro de 2026 no Windows 11 x64, com Intel Core i5-1235U, GCC 15.2.0 e Intel Iris Xe. O núcleo foi compilado em Release pelo preset `core-release`. A extensão e o jogo usaram Release e Godot 4.8 com OpenGL 3.3.

## Arquivos da etapa

| Tipo | Arquivos |
|---|---|
| Novos no núcleo | `engine/world/generation/fields.hpp`, `geography.hpp`, `geography.cpp`, `hydrology.hpp` e `hydrology.cpp` na mesma pasta. |
| Modificados no núcleo | `engine/spatial/grid.hpp`, `grid.cpp`, `engine/world/generation/terrain_generator.hpp`, `terrain_generator.cpp`, `engine/world/terrain/world.hpp` e `world.cpp`. |
| Integração e interface | `integration/godot/xy_world.cpp`, `game/project.godot`, `game/scenes/world.tscn`, `game/scripts/world_view.gd` e `game/rendering/terrain_view.gd` foram alterados. `game/rendering/geography.gdshader` e seu UID foram adicionados. |
| Testes e build | `tests/engine_tests.cpp`, `tests/godot_smoke.gd`, `tests/measure_game.ps1`, `benchmarks/terrain_benchmarks.cpp`, `CMakeLists.txt` e `vcpkg.json` foram alterados. |
| Documentação | `README.md` foi atualizado. `documentation/geografia.md` e este relatório são novos. |

## Testes

- **21/21 testes GoogleTest passaram.** A suíte inclui 20 seeds distintas em 128 × 96, terrenos artificiais para declive, conexão com as bordas, bacia com e sem aporte e escoamento acíclico. Também verifica o limite de 4.096, o intervalo de seeds de 64 bits, a ordem dos chunks, a equivalência das camadas com duas divisões de chunks e a regeneração.
- **Godot headless e gráfico passaram.** Os testes carregaram a GDExtension, verificaram os dez modos, os três níveis de detalhe, a independência entre visualização e dados, a câmera nas bordas, a inspeção de célula e a troca assíncrona de mundos. Três regenerações completas foram executadas no ensaio gráfico.
- O teste intermediário começou com um zoom fixo que selecionava outro nível em resolução headless. O caso passou a calcular o zoom com base no tamanho real do viewport. A repetição passou nos dois ambientes.

## Google Benchmark

A geração foi medida com Google Benchmark 1.9.5 em Release. Para a seed `425729344589`, cada resolução teve três iterações. O benchmark inclui criação, cálculo de todas as camadas, estatísticas e liberação. O tempo de CPU inclui as mesmas operações, com a granularidade de medição do Windows. [Protocolo e comandos](../README.md#medir)

| Resolução | Tempo de parede | Tempo de CPU | Milhões de células/s |
|---|---:|---:|---:|
| 512 × 512 | 45,58 ms | 41,67 ms | 5,75 |
| 1.024 × 1.024 | 174,32 ms | 177,08 ms | 6,02 |
| 2.048 × 2.048 | 717,64 ms | 718,75 ms | 5,84 |
| 4.096 × 4.096 | 3.304,52 ms | 3.291,67 ms | 5,08 |

| Fase, 4.096 × 4.096 | Tempo médio |
|---|---:|
| Macrogeografia | 86,05 ms |
| Elevação | 829,14 ms |
| Inclinação | 482,00 ms |
| Hidrografia | 1.246,37 ms |
| Geologia | 81,49 ms |
| Superfície | 362,30 ms |
| Ambiente | 2,54 ms |
| Estatísticas | 200,93 ms |

Na Etapa 02, o benchmark equivalente de construção e liberação do mundo padrão registrou **1.198,28 ms** e **64 MiB** de dados persistentes. Nesta etapa, o total foi **3.304,52 ms** e **196,27 MiB**, incluindo as novas camadas. Os buffers temporários da hidrografia somam **160,50 MiB** estimados. O JSON `build/geography-benchmark.json` contém tempos por fase, memória por camada, áreas por material, distribuição das inclinações e contagem de regiões.

## Diversidade a 4.096 × 4.096

| Seed | Terra | Oceano | Lagos | Rios | Altitude mín. / média / máx., m | Prof. máx., m | Regiões de terra / oceano / lagos |
|---|---:|---:|---:|---:|---|---:|---|
| 425729344589 | 66,08% | 18,36% | 14,78% | 0,78% | −567 / 245 / 2.463 | 593 | 136 / 10 / 557 |
| 1 | 69,28% | 20,95% | 9,45% | 0,33% | −471 / 292 / 2.650 | 916 | 85 / 10 / 371 |
| 17 | 17,85% | 80,63% | 1,36% | 0,16% | −1.120 / −291 / 1.799 | 1.120 | 34 / 2 / 86 |
| 2026 | 67,68% | 11,41% | 20,49% | 0,43% | −541 / 232 / 2.471 | 661 | 68 / 9 / 409 |
| 18446744073709551615 | 42,09% | 53,13% | 4,48% | 0,29% | −1.021 / −25 / 2.314 | 1.021 | 69 / 5 / 327 |

Os números de regiões usam conectividade cardinal e cada classe é contada separadamente. A maior profundidade pode pertencer a uma bacia interna. As quatro seeds suplementares tiveram uma iteração completa cada, com tempos entre 2,76 e 4,23 s nesta rodada. Na seed máxima, foram registrados 3,16 s de CPU durante 4,23 s decorridos. As seeds medidas incluem configurações predominantemente terrestres e predominantemente oceânicas.

Na seed de referência, as inclinações **inferiores a 3°**, de **3° a menos de 12°**, de **12° a menos de 28°** e de **28° ou mais** representaram, respectivamente, **9,09%**, **53,16%**, **21,81%** e **15,94%**. Os materiais superficiais mais extensos nessa seed foram sedimentos (**411,58 km²**), cascalho (**313,32 km²**) e argila (**286,10 km²**). A interface apresenta todas as áreas por material.

## Jogo, RAM e CPU

O ensaio gráfico usou janela de 1.152 × 768, sincronização vertical desativada e limite de 120 FPS. Cada fase de visualização teve 240 quadros. A movimentação rápida deslocou a câmera em até nove células horizontais por quadro no zoom máximo. FPS próximos ao limite descrevem o comportamento no regime medido.

| Fase | FPS médios | Maior intervalo de quadro | RAM residente média | CPU, equivalente a um núcleo |
|---|---:|---:|---:|---:|
| Visão geral | 120,0 | 8,56 ms | 465,11 MiB | 26,8% |
| Zoom intermediário | 120,0 | 8,63 ms | 458,76 MiB | 30,4% |
| Zoom máximo | 120,0 | 8,48 ms | 457,11 MiB | 14,4% |
| Movimento rápido | 120,0 | 8,42 ms | 456,47 MiB | 20,9% |

O **pico residente do processo foi 779,39 MiB** e o **máximo de memória privada amostrado foi 681,06 MiB**. A meta de 3 GB foi cumprida. As três regenerações do jogo levaram **3,79 s**, **3,68 s** e **3,53 s**. A CPU média durante elas variou de **119,7% a 122,3% de um núcleo lógico**, considerando o worker do terreno e a interface. Após as regenerações, a RAM residente média voltou para **456,14**, **446,16** e **396,97 MiB** nas respectivas janelas de observação.

O ensaio usa o relógio do jogo e amostras de memória e CPU do processo no Windows. Uma janela curta mede o comportamento durante essas operações. Sessões prolongadas, consumo de GPU e FPS com o limite desativado ficam para medições futuras.

Os registros ficam em `build/geography-game-benchmark/process.csv` e `build/geography-game-benchmark/godot.log`. As capturas `visao-geral.png`, `intermediario.png`, `detalhe.png`, `drenagem.png` e `seed-17.png` estão na mesma pasta.
