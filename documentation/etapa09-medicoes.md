# Etapa 09 · Validação e medições da versão 0.9.0

Em 15/12/2026, com quatro regiões térmicas, movimentação da câmera e zoom, a mediana chegou a **120,02 FPS**, **60,13 ticks/s** e **8,537 ms no P99**. O maior pico de memória residente foi **739,91 MiB** no carregamento, abaixo da meta de 3 GB. Com quatro regiões e FPS ilimitado, a mediana diminuiu 10,9% em relação à versão 0.8. Os intervalos das rodadas se sobrepõem.

## Verificação funcional

Os [89 testes nativos do núcleo](../build/etapa09-ctest.log) passaram, incluindo os 76 anteriores sem alteração e os [13 novos](../tests/solar_tests.cpp). A [compilação com extensão](../build/etapa09-release-test.log) repetiu os mesmos 89 com sucesso. Ambos os presets foram compilados em Release.

| Caso | Resultado verificado |
|---|---|
| A · Calendário | Em 86.400 s, o dia absoluto avançou uma unidade e a hora local se repetiu. O ano orbital completou 365,2422 dias. |
| B · Meio-dia | No equador, meio dia após o equinócio exato, a irradiância ficou a menos de 0,01 W/m² de 1.361 W/m². |
| C · Noite | Fluxo direto zero inclusive na face voltada ao Sol sob o horizonte. A perda do estoque noturno correspondeu à emissão dentro de 0,001 J. |
| D · Partição | 1 m² a 1.000 W/m² por 10 s com α = 0,2 recebeu 10.000 J, absorveu 8.000 J e refletiu 2.000 J. |
| E · Emissão | Rocha e areia a 300 K, ε = 0,92 e fundo de 3 K deram o mesmo fluxo de aproximadamente 422,56 W/m². |
| F · Continuidade | Salvamento no tick 133, entre passos radiativos, seguido por 1.327 ticks. A execução retomada e a contínua tiveram contadores e checksum finais idênticos no tick 1.460. |

Os casos adicionais cobrem solstícios, equinócios, hemisférios, polos, horizonte, azimute, inclinação, massa, albedo, transições da água e isolamento da bancada. Um sólido de 10⁻⁹ kg iniciado em 2.000 K resfriou em direção a 3 K sem cruzar o equilíbrio. Uma amostra com emissividade zero que ultrapassaria o limite térmico foi recusada. A ativação no tick 90 recebeu apenas meio segundo de radiação até o tick 120. Uma troca de latitude preservou a partição temporal. O teste de independência de FPS comparou 30, 60, 120 e 144 quadros/s, nas velocidades 1×, 2×, 5× e 10×. A pausa conservou os contadores.

A primeira execução do teste anterior de conservação detectou resíduo de 0,000477 J diante da tolerância de 0,0001 J. A soma compensada e as correções por superfície resolveram a falha mantendo a tolerância. As assinaturas de terreno de 96² e 4.096² células para as seeds 17, 425729344589 e 18446744073709551615 coincidiram byte a byte nos dois relatórios. O mundo maior usa amostragem com passo 7. [Versão 0.8](../build/etapa08-signatures.txt) · [Versão 0.9](../build/etapa09-signatures.txt)

Os seis ensaios do Godot sem janela passaram com código zero. O Godot registrou uma falha de leitura dos certificados raiz do Windows na inicialização sem janela. Os ensaios são locais e independem de rede. [Terreno](../build/etapa09-godot_smoke.log) · [Mecânica](../build/etapa09-physics_smoke.log) · [Termodinâmica](../build/etapa09-thermal_smoke.log) · [Química](../build/etapa09-chemistry_smoke.log) · [Persistência](../build/etapa09-persistence_smoke.log) · [Câmera e Sol](../build/etapa09-solar_smoke.log)

O teste de rolagem anterior passou a escolher uma posição fora do painel na janela virtual de 64 × 64, cujo centro fica dentro do painel. O [teste solar](../tests/solar_smoke.gd) envia eventos à fila de entrada do Godot. Confere arraste central, proteção do painel, seleção, posição sob a roda e deslocamento final de 30 células para 240 pixels no zoom 8, em 30, 60 e 120 eventos. Com a simulação pausada, as prévias e a navegação conservaram o tick e as leituras solares. O teste também passou com [renderização gráfica](../build/etapa09-capturas/godot.log).

## Compatibilidade dos arquivos

- A [amostra da DLL 0.8](../tests/fixtures/universe-0.8.bin) tem 4.298 bytes, tick 73, água com metade da massa fundida na bancada, um recipiente químico e uma região ativa. Foi carregada, avançada até o tick 120, gravada na versão 0.9 e relida. A amostra da versão 0.7 também continuou legível.
- Um [universo de teste de 4.096 × 4.096](../build/solar-migration.log) entrou no tick 1.494 com quatro regiões térmicas e contadores solares zerados. A nova revisão 3 preservou os [hashes SHA-256 das revisões 1 e 2](../build/solar-legacy-hashes.log).
- Em um ensaio separado com retenção de um automático, as revisões 1 e 2 da 0.8 permaneceram intactas após a gravação dos automáticos 3 e 4 pela 0.9. A limpeza retirou apenas o 3. [Registro da retenção](../build/solar-auto/check.log)
- Nas três medições gráficas 0.9, o teste verificou igualdade das leituras solares antes e depois do carregamento no tick 1.492. Os diretórios eram de teste, separados dos universos do jogador.

## Desempenho gráfico

Windows x64, Godot 4.8 estável, OpenGL 3.3 Compatibility, Intel Iris Xe, driver 32.0.101.7092. Núcleo C++ e extensão em Release. A biblioteca godot-cpp local usa o mesmo template de depuração nas duas versões. Janelas de 1.152 × 768, sincronização vertical desativada, seed 425729344589, 4.096² células, mapa natural e relógio a 1×. A versão 0.8 foi copiada antes da alteração da câmera e usa sua DLL original. Foram três rodadas por versão em sequência, sem alternância aleatória.

Cada cenário aquece por 1 s e mede por 4 s. FPS médio é o número de quadros dividido pelo tempo real decorrido. O 1% low é o inverso da média das durações do 1% mais lento. P99 usa o percentil 99 das durações. As tabelas mostram a **mediana das três rodadas** por métrica. CPU é tempo do processo dividido pelo tempo decorrido, com 100% correspondendo a um núcleo lógico. RAM é a média do conjunto residente no marcador de fase. As amostras do sistema são espaçadas em cerca de 60 ms e o marcador anterior pode incluir o aquecimento seguinte. [Valores individuais das seis rodadas](etapa09/rodadas.csv) · [Medição gráfica](../tests/solar_render.gd) · [Coleta do processo](../tests/measure_game.ps1)

| Versão e cenário | FPS médio | 1% low | Média ms | P99 ms | Ticks/s | CPU % | RAM MiB |
|---|---:|---:|---:|---:|---:|---:|---:|
| 0.8 · 0 regiões, livre | 1.871,03 | 976,94 | 0,534 | 0,883 | 60,00 | 151,6 | 548,6 |
| 0.9 · 0 regiões, livre | 1.833,83 | 941,97 | 0,545 | 0,915 | 60,00 | 150,3 | 558,6 |
| 0.8 · 0 regiões, 120 | 120,02 | 117,70 | 8,332 | 8,413 | 59,89 | 60,1 | 542,6 |
| 0.9 · 0 regiões, 120 | 120,02 | 117,29 | 8,332 | 8,401 | 59,89 | 58,8 | 551,5 |
| 0.8 · 4 regiões, livre | 2.219,35 | 1.061,06 | 0,451 | 0,811 | 60,00 | 148,4 | 497,9 |
| 0.9 · 4 regiões, livre | 1.977,97 | 1.023,75 | 0,506 | 0,872 | 60,00 | 153,6 | 503,8 |
| 0.8 · 4 regiões, 120 | 120,02 | 117,88 | 8,332 | 8,404 | 59,89 | 31,6 | 495,8 |
| 0.9 · 4 regiões, 120 | 120,02 | 118,57 | 8,332 | 8,379 | 59,89 | 34,8 | 502,0 |
| 0.8 · câmera, 120 | 120,02 | 116,63 | 8,332 | 8,445 | 60,14 | 25,3 | 493,1 |
| 0.9 · câmera, 120 | 120,02 | 116,46 | 8,332 | 8,537 | 60,13 | 21,4 | 498,3 |

Na câmera, quatro regiões continuaram ativas enquanto o enquadramento se deslocou e o zoom oscilou entre 4 e 12. Na 0.9 o P99 oscilou de 8,384 a 8,673 ms e o 1% low de 113,88 a 117,81 FPS. A medição descreve a cadência dos quadros, sem medir latência física do mouse até a tela. Os FPS ilimitados com regiões ativas variaram de 1.870 a 2.302 na 0.8 e de 1.786 a 2.003 na 0.9. A amostra não permite separar o custo do modelo das oscilações da máquina. A taxa de quadros processados em janela oculta pode exceder a taxa de atualização do monitor.

| Operação | 0.8 mediana | 0.9 mediana | Intervalo 0.9 |
|---|---:|---:|---:|
| Geração nativa | 6,707 s | 6,846 s | 6,775–6,905 s |
| Início com primeira gravação | 9,393 s | 9,462 s | 9,440–9,530 s |
| Salvar quatro regiões | 1,717 s | 1,717 s | 1,667–1,733 s |
| Carregar quatro regiões | 1,177 s | 1,219 s | 1,179–1,252 s |
| Arquivo comprimido | 97.202.497 B | 97.337.944 B | 97.337.141–97.337.944 B |
| Pico residente do processo | 734,28 MiB | 739,75 MiB | 739,68–739,91 MiB |

## Núcleo isolado

[Google Benchmark em Release](../benchmarks/solar_benchmarks.cpp), três repetições, mediana do tempo real. A posição solar completa custou **276 ns**. Uma troca radiativa de uma amostra de areia durante 1 s custou **58,8 ns** em sequência longa que se aproxima do equilíbrio. A população regional inclui o acesso ao estoque, fases, normais, contadores e correções. A segunda coluna mede somente radiação. A terceira inclui os 60 ticks de um segundo com a condução. O mundo de 128² e as ativações ficam fora da janela cronometrada. A memória se refere aos vetores da rede térmica após o ensaio completo. [Resultado bruto](../build/etapa09-benchmark.json)

| Regiões ativas | Radiação por segundo simulado | 60 ticks completos | Memória regional estimada |
|---:|---:|---:|---:|
| 1 | 0,136 ms | 0,240 ms | 711 KiB |
| 4 | 0,594 ms | 0,918 ms | 2.619 KiB |
| 16 | 2,452 ms | 3,691 ms | 11.460 KiB |

O ensaio de 16 regiões foi nativo. As medições gráficas usaram até quatro regiões. Os ensaios de regressão incluem a química, enquanto o cenário de desempenho gráfico isola o terreno sem recipientes químicos ativos.

## Capturas

O teste ajustou a hora inicial no tick zero para registrar meia-noite e meio-dia. As imagens seguintes usam uma região ativa depois de 65 ticks. Os valores instantâneos de FPS nas capturas incluem a inicialização e a captura de tela. As medições de desempenho foram feitas em execuções separadas.

| Meio-dia | Meia-noite |
|---|---|
| ![Dia](etapa09/dia.png) | ![Noite](etapa09/noite.png) |
| **Irradiância incidente** | **Irradiância absorvida** |
| ![Incidente](etapa09/incidente.png) | ![Absorvida](etapa09/absorvida.png) |
| **Areia e água em 24 horas** | **Amostras ao longo de um ano** |
| ![Laboratório](etapa09/laboratorio.png) | ![Ano](etapa09/ano.png) |

## Reprodução

Após [compilar e importar](../README.md#compilar-e-abrir), use os comandos de teste e medição do [README](../README.md#testar). Para a referência anterior, indique a cópia da pasta game da 0.8, incluindo a DLL. Execute cada medição gráfica três vezes, sem outros ensaios simultâneos. A última linha grava capturas em uma pasta que deve existir.

    powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests\measure_game.ps1 -Solar baseline -ProjectDirectory build\solar-08
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests\measure_game.ps1 -Solar final
    "%GODOT_EXE%" --path "%CD%\game" --script "%CD%\tests\solar_smoke.gd" --max-fps 120 -- "%CD%\build\etapa09-capturas"

[Equações, arquitetura e limites científicos](astronomia.md)
