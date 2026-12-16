# Relatório de validação da Etapa 04

Validação em 10 de dezembro de 2026 no Windows 11 x64, com Intel Core i5-1235U, GCC 15.2.0 e Intel Iris Xe. O núcleo usou `core-release`. O jogo usou Release com Godot 4.8 e OpenGL 3.3.

## Arquivos

| Área | Alterações |
|---|---|
| Catálogo, matéria e geologia | Novos `engine/materials/material_catalog.hpp` e `.cpp`, `engine/physics/matter.hpp` e `.cpp`, `engine/physics/units.hpp` e `engine/geology/strata.hpp` e `.cpp`. |
| Mundo | `engine/world/generation/geography.hpp` e `.cpp` passaram a consultar o catálogo. `engine/world/terrain/world.hpp` e `.cpp` possuem as espessuras e o inventário agregado. |
| Godot | Alterados `integration/godot/xy_world.cpp`, `game/project.godot`, `game/xy.gdextension`, `game/scenes/world.tscn`, `game/scripts/world_view.gd` e `game/rendering/geography.gdshader`. Adicionada a visualização `game/rendering/column_view.gd` e seu UID. |
| Testes e build | Novos `tests/matter_tests.cpp` e `tests/geography_signature.hpp`. Alterados `tests/godot_smoke.gd`, `tests/measure_game.ps1`, `benchmarks/terrain_benchmarks.cpp`, `CMakeLists.txt` e `vcpkg.json`. |
| Documentação | Atualizado `README.md`. Novos `documentation/materia.md` e este relatório. |

## Testes e compatibilidade

O núcleo passou **32 de 32 testes GoogleTest**, incluindo os 21 da Etapa 03, limites numéricos e verticais, validação das propriedades, determinismo, inventário por material, comparação de totais com consultas individuais e regeneração.

| Caso controlado | Resultado |
|---|---|
| A · camada de 0,8 m, área de 100 m² e densidade aparente de 1.500 kg/m³ | 80 m³ e 120.000 kg |
| B · 100 m³, porosidade 0,40 e partículas de 2.500 kg/m³ | 40 m³ de poros, 60 m³ de partículas e 150.000 kg |
| C · 100 m², água com 2 m de profundidade e densidade de teste de 1.000 kg/m³ | 200 m³ e 200.000 kg |
| D · coluna de 20 m com cobertura de 0,8 m | 19,2 m de substrato e soma de 20 m |

As assinaturas da geografia coincidiram bit a bit antes e depois para as seeds **17**, **425729344589** e **18446744073709551615**. A verificação cobriu todas as células nos mundos de 96 × 96 e uma malha de amostragem com passo 7 nos mundos de 4.096 × 4.096. A assinatura inclui altitude, inclinação, materiais, tipo e nível da água, drenagem, macroformas e estimativas ambientais. Os arquivos `build/etapa03-signatures.txt` e `build/etapa04-signatures.txt` registram os resultados.

As verificações headless e gráfica do Godot passaram. Elas consultaram o catálogo, a profundidade configurada, os quinze mapas, a coluna inspecionada e o inventário mundial. O ensaio gráfico acompanhou três regenerações consecutivas. Os dados físicos da célula selecionada permaneceram iguais após movimentar a câmera, mudar o zoom e selecionar outros mapas.

## Google Benchmark em Release

O ensaio de mundo completo usou a seed `425729344589`, 4.096 × 4.096 células e três iterações por versão. Inclui geração e liberação do mundo. A Etapa 03 foi medida antes da alteração com o binário anterior, na mesma máquina.

| Métrica | Etapa 03 | Etapa 04 |
|---|---:|---:|
| Geração completa, tempo de parede | 3,935 s | 4,330 s |
| Geração completa, tempo de CPU | 3,849 s | 4,260 s |
| Camadas persistentes, tamanho estimado | 196,27 MiB | 228,27 MiB |
| Geração das espessuras, tempo médio | — | 537,35 ms |
| Estatísticas físicas, tempo médio | — | 68,56 ms |
| Nova camada de espessura | — | 32,00 MiB |

As fases novas somaram 605,91 ms no ensaio da Etapa 04. A diferença de 394 ms no total da rodada também incorpora a variação nas fases geográficas compartilhadas entre as duas compilações.

| Operação isolada | Tempo de parede médio |
|---|---:|
| Buscar material e ler densidade de referência | 2,94 ns |
| Calcular massa com densidade e volume | 2,18 ns |
| Calcular volume com área e espessura | 2,22 ns |
| Consultar a matéria de uma célula em 512 × 512 | 72,31 ns |
| Consultar a matéria de uma célula em 4.096 × 4.096 | 170,36 ns |

A consulta de célula percorreu um milhão de posições num raster pré-gerado. Os resultados brutos estão em `build/etapa03-baseline-release.json` e `build/matter-benchmark.json`. As estatísticas e a geração dos estratos têm cronômetros separados no JSON.

## Inventário obtido na seed medida

| Quantidade | Resultado |
|---|---:|
| Volume subterrâneo contabilizado, incluindo poros | 33,5544 km³ |
| Volume de partículas sólidas | 30,6630 km³ |
| Volume de poros | 2,8914 km³ |
| Massa seca | 83.587,47 Mt |
| Volume da água superficial | 69,8563 km³ |
| Massa da água superficial | 69.730,60 Mt |
| Massa combinada contabilizada | 153.318,06 Mt |
| Espessura superficial mínima, média e máxima | 0,00 / 1,37 / 7,24 m |

Os volumes subterrâneos cobrem exclusivamente a faixa de 20 m da configuração usada. A aba **Inventário** apresenta a distribuição de volume e massa pelos 11 materiais. [Catálogo, métodos de cálculo e hipóteses](materia.md)

## Godot, memória residente e CPU

O ensaio gráfico usou resolução de 1.152 × 768, OpenGL 3.3, sincronização vertical desativada e limite de 120 FPS. Cada fase de câmera foi medida em 240 quadros após uma breve estabilização. A coluna de CPU usa 100% para o equivalente a um núcleo lógico.

| Fase | FPS médios | Maior intervalo de quadro | RAM residente média | CPU média |
|---|---:|---:|---:|---:|
| Visão geral | 120,0 | 8,59 ms | 494,17 MiB | 30,9% |
| Visão intermediária | 120,0 | 8,41 ms | 486,77 MiB | 36,2% |
| Zoom máximo | 120,0 | 8,42 ms | 498,88 MiB | 19,1% |
| Movimento rápido | 120,0 | 8,42 ms | 498,75 MiB | 23,4% |

O pico residente do processo foi **822,78 MiB**, comparado aos **779,39 MiB** do ensaio gráfico da Etapa 03. Foram amostrados até **742,88 MiB** de memória privada na rodada final. Uma rodada de verificação anterior da Etapa 04 indicou 846,17 MiB residentes. Ambos os picos ficaram abaixo da meta de 3 GB.

| Regeneração | Tempo de geração | CPU média | RAM residente média após a troca |
|---|---:|---:|---:|
| Seed 17 | 4,364 s | 120,4% | 499,60 MiB |
| Seed 2026 | 4,280 s | 115,4% | 472,31 MiB |
| Seed 18446744073709551615 | 4,611 s | 117,8% | 416,96 MiB |

O ensaio mede o processo Godot com o mundo anterior disponível durante a troca. Os tempos e a RAM variam conforme carga e seed. Os resultados de FPS refletem o limite configurado. As amostras e logs estão em `build/matter-game-benchmark/process.csv` e `build/matter-game-benchmark/godot.log`. As capturas `coluna.png`, `inventario.png`, `espessura.png` e `volume-agua.png` estão no mesmo diretório.

## Ocorrências de integração

O Windows bloqueou a gravação da DLL anterior porque a versão em execução a mantinha aberta. A Etapa 04 usa `game/bin/xy_integration_0_4.dll`. A sessão aberta manteve sua DLL carregada e pôde continuar em execução durante a preparação da versão nova.

## Limites e itens de etapas futuras

O inventário é estático. A água segue a distribuição da Etapa 03 e ocupa a área horizontal inteira de cada célula úmida no cálculo. Os poros do sólido contabilizado são tratados a seco. O modelo guarda até duas camadas sólidas; escavações, poros saturados, depósitos mais profundos, fluxos de matéria e dinâmica física ficam para etapas posteriores. Os valores aproximados e os mecanismos de validação estão descritos na [documentação de matéria](materia.md).
