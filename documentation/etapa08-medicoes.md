# Etapa 08 · validação e medições

A versão **0.8.0** amplia o núcleo C++ e a GDExtension com os catálogos, reservatórios químicos esparsos, quatro direções de reação e a bancada de química. A atualização ocorre em 4 Hz no mundo padrão de 60 Hz. A compressão continua em Zstandard e o índice local continua em SQLite. [Modelos, fórmulas e fontes](quimica.md)

## Verificações

| Verificação | Resultado |
|---|---|
| Núcleo Release antes da etapa | 64 de 64 testes passaram. |
| Núcleo Release com a química | 76 de 76 testes passaram, incluindo os 64 anteriores. |
| Catálogos e conversões | 118 IDs, pesos padrão, intervalos, isótopos de referência, frações geológicas e conversões válidos. 18,015 g de H₂O equivalem a 1 mol. |
| Balanços e cinética | As duas proporções de H₂ solicitadas produziram 2 mols adicionais de H₂O em bancada com capacidade térmica suficiente. No caso de excesso, sobrou 1 mol de H₂. Os testes rejeitaram uma reação com elemento faltante e outra com carga divergente. |
| Soluções e energia | pH 3 para 0,001 mol/L em solução ideal, dissolução limitada por energia, saturação e precipitação de NaCl, troca térmica entre as bancadas e transições de fase da mesma água. |
| Continuidade química | Um mundo executou 1.500 ticks. O outro salvou no tick 455 e completou os 1.045 restantes após a leitura. Ambos geraram o mesmo checksum final, com avanço de reação, pulso, energia, inventário e localização restaurados. |
| Migração do arquivo 0.7 | A amostra de 2.367 bytes foi produzida com a DLL 0.7, na seed máxima de 64 bits. A leitura preservou 1 kg de água em meia fusão e o tick 1, abriu a bancada química vazia e publicou uma cópia 0.8 separada. O checksum do original permaneceu igual. |
| Godot headless | O menu abriu um universo, configurou e gravou o limite de FPS, exibiu catálogos, pH e gráficos, integrou a troca térmica e restaurou uma neutralização em andamento. Após restaurar, o avanço reproduziu o estado do ensaio contínuo. |

A amostra 0.7 está em [tests/fixtures/universe-0.7.bin](../tests/fixtures/universe-0.7.bin), com SHA-256 e64811a31b4fce2a390a64f2559cb77eb33b37699c9cd961fa2bef084bfb0329. Foi produzida para o teste, em grade de 16 × 16, chunk de 8 × 8, escala de 10 m, seed 18446744073709551615, 1 kg de gelo a 0 °C, aporte de 166.750 J e avanço manual de um tick. [Testes C++](../tests/chemistry_tests.cpp) · [Teste de integração](../tests/chemistry_smoke.gd) · [Saída do CTest](../build/etapa08-ctest.log)

## Método da medição gráfica

O ensaio carrega a visão geral de um universo de 4.096 × 4.096 células, com seed 425729344589, em 1.152 × 768, OpenGL Compatibility e Intel Iris Xe. Cada fase aguarda um segundo de estabilização e abre uma janela de quatro segundos. O 1% low é o inverso da duração média do 1% de quadros mais lentos. P99 é o percentil 99 da duração do quadro. Os ticks efetivos vêm do relógio C++ da simulação, mantida a 1×. A CPU é o tempo de processador do jogo por janela real, expresso em porcentagem de um núcleo lógico. A RAM é o conjunto residente amostrado a cada 60 ms. As configurações globais do Windows e do driver permaneceram como estavam.

A primeira medição válida ocorreu antes do código químico, com a DLL 0.7 e as mesmas opções de FPS e diagnóstico. Ela obteve **1.834,81 FPS**, 936,79 de 1% low, 0,545 ms por quadro e 59,99 ticks/s em ilimitado. A 120 FPS, obteve **120,02 FPS** e 60,14 ticks/s. Uma tentativa anterior ficou com o relógio parado e foi descartada. Para reduzir a diferença entre sessões, a DLL 0.7 voltou a ser medida em uma cópia isolada da interface, seguida pela 0.8. [Primeira medição válida](../build/chemistry-baseline-20261215-111023/godot.log) · [Repetição da 0.7](../build/chemistry-baseline-20261215-113615/godot.log)

Os ensaios ativos ativam dissolução em 1.000 recipientes simples. A reação progride pelo scheduler e os reservatórios são conferidos após salvar e recarregar. O restante do mundo permanece na mesma visão geral. A diferença entre as rodadas ilimitadas mostra a sensibilidade ao estado da máquina. Uma rodada intermediária da 0.8 obteve 1.013,75 FPS com química inativa e 948,59 FPS com química ativa. Na repetição pareada, os valores foram 1.989,82 e 2.009,91. A renderização a 120 FPS e o relógio ficaram estáveis nos dois cenários. [Rodada intermediária](../build/chemistry-final-20261215-113317/godot.log) · [Repetição pareada](../build/chemistry-final-20261215-113639/godot.log)

## Resultados gráficos em Release

A tabela compara a repetição da 0.7 com a última medição da DLL entregue. FPS acima da taxa física da tela são a cadência do jogo medida no loop de quadros. O ensaio teve VSync desligado. Nenhum teto externo foi identificado nas fases ilimitadas.

| Motor e cenário | FPS médio | 1% low | Quadro médio | P99 quadro | Ticks/s | CPU | RAM residente média |
|---|---:|---:|---:|---:|---:|---:|---:|
| 0.7 · ilimitado | 1.865,30 | 922,36 | 0,536 ms | 0,912 ms | 59,99 | 147,8% | 550,77 MiB |
| 0.7 · limite 120 | 120,02 | 119,36 | 8,332 ms | 8,371 ms | 60,13 | 34,0% | 550,71 MiB |
| 0.8 · química inativa · ilimitado | 1.856,09 | 962,56 | 0,539 ms | 0,915 ms | 59,99 | 151,9% | 549,53 MiB |
| 0.8 · química inativa · limite 120 | 120,02 | 116,84 | 8,332 ms | 8,423 ms | 60,13 | 59,0% | 547,01 MiB |
| 0.8 · 1.000 ativos · ilimitado | 2.259,75 | 1.144,64 | 0,443 ms | 0,766 ms | 60,00 | 152,9% | 514,30 MiB |
| 0.8 · 1.000 ativos · limite 120 | 120,02 | 119,31 | 8,332 ms | 8,372 ms | 60,14 | 36,4% | 505,32 MiB |

O resultado de FPS ilimitado com química ativa variou em ambas as direções entre as rodadas. Os números descrevem o cenário e a máquina medidos, com variação suficiente para impedir atribuir um ganho de renderização à química. [Log bruto e métricas da última rodada](../build/chemistry-final-20261215-113834/godot.log) · [Amostras de CPU e memória](../build/chemistry-final-20261215-113834/process.csv)

| Operação no mundo padrão | 0.7 · repetição | 0.8 · último ensaio |
|---|---:|---:|
| Geração nativa | 6,982 s | 6,808 s |
| Geração, primeiro salvamento e entrada | 9,751 s | 9,492 s |
| Salvamento manual pelo jogo | 1,692 s | 1,675 s |
| Carregamento pelo jogo | 1,170 s | 1,238 s |
| Tamanho cru do salvamento manual | 235.143.801 B | 235.265.213 B |
| Tamanho comprimido do salvamento manual | 96.827.568 B | 96.827.734 B |
| Pico residente observado, durante a leitura | 742,75 MiB | 747,35 MiB |

A 0.8 confirmou **1.000 reservatórios restaurados** no tick 1.193. O pico do jogo ficou abaixo da meta de 3 GB. As amostras incluem a leitura enquanto o mundo anterior está em memória. O arquivo comprimido contou com 1.000 estoques quase idênticos, o que favorece a compressão.

## Google Benchmark em Release

Medianas de três repetições. Um par de consultas indexadas a elemento e substância levou **1,94 ns**. Uma transferência interna de NaCl levou **119 ns**. O cálculo conjunto de limite estequiométrico e validação de balanceamento levou **64,24 ns**. O ensaio de rede parte de dois componentes por reservatório e mede uma atualização ativa de 0,25 s simulados, com a preparação fora da janela medida. A memória modelada contabiliza a capacidade dos vetores, sem o alocador nem o resto do processo.

| Reservatórios | Balanço elementar | Atualização ativa | Memória contabilizada na rede ativa |
|---:|---:|---:|---:|
| 100 | 0,319 µs | 17,58 µs | 17,50 KiB |
| 1.000 | 2,322 µs | 179,02 µs | 140,06 KiB |
| 10.000 | 24,10 µs | 1,882 ms | 2,09 MiB |
| 100.000 | 437,76 µs | 20,62 ms | 17,03 MiB |

A rodada de 100.000 é um ensaio nativo com recipientes simples. Cada atualização ocorre a cada 15 ticks no mundo padrão. A faixa ultrapassa a duração de um tick individual, 16,67 ms, de modo que o tempo pode avançar para o próximo intervalo do relógio em uma máquina sob carga. O ensaio gráfico usa 1.000 recipientes. [Dados brutos do Google Benchmark](../build/chemistry-benchmark.json)

## Regressões e evidências

- As seis assinaturas para três seeds e dois tamanhos de mundo coincidiram byte a byte com a Etapa 07. [Assinaturas](../build/etapa08-signatures.txt)
- Um universo completo desligado no tick 594 foi aberto a partir das revisões 0.7 pela versão 0.8. O novo salvamento publicou a revisão 3. Os hashes SHA-256 das duas revisões antigas permaneceram idênticos. [Log da migração completa](../build/chemistry-full-migration.log)
- Cinco ensaios do Godot passaram em headless, cobrindo mundo, mecânica, termodinâmica, persistência e química. O Godot registrou uma falha de leitura do armazenamento de certificados do Windows no ambiente de teste. Os ensaios locais concluíram com código zero. [Mundo](../build/etapa08-godot_smoke.log) · [Mecânica](../build/etapa08-physics_smoke.log) · [Termodinâmica](../build/etapa08-thermal_smoke.log) · [Persistência](../build/etapa08-persistence_smoke.log) · [Química](../build/etapa08-chemistry_smoke.log)
- O Godot também executou o ensaio gráfico da bancada. [Catálogo de elementos](../build/etapa08-capturas/elementos.png) · [Solução com pH 3](../build/etapa08-capturas/solucao-e-balanco.png) · [Gráfico de temperatura](../build/etapa08-capturas/grafico-quimico.png)

Os limites científicos desta etapa são o pH ideal, a solubilidade de referência, a cinética demonstrativa e a evolução restrita a recipientes experimentais. A faixa de precisão e os casos em que as leituras ficam indisponíveis estão descritos na documentação do modelo. [Limites científicos e execução](quimica.md) · [Comandos para reprodução](../README.md#testar)
