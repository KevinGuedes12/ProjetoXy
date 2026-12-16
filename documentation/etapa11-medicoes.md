# Etapa 11 · 0.11.0

## Verificação

A suíte Release terminou com **107/107 testes C++** em 6,26 s nesta máquina. Os [11 testes hídricos](../tests/water_tests.cpp) se somam aos 96 anteriores. Nenhum teste de regressão foi removido. A versão final inclui uma verificação para rejeitar inventários desequilibrados antes de abrir o arquivo de saída.

| Ensaio | Evidência e alcance |
|---|---|
| Encosta e crista | A bacia baixa recebe líquido, entalpia e íons. Uma soleira acima da lâmina bloqueia a água até o nível subir. Com níveis iguais a transferência é zero. O teste de muitas saídas verifica o limite conjunto. |
| Fases | Evaporação abaixo da ebulição com 2,4662 MJ/kg a 15 °C, condensação com aquecimento do ar, atraso da chuva, retirada e devolução de calor no patamar de fusão e transferência de vapor de película quente. |
| Solo e química | O teste com poros para 50 kg atinge exatamente essa capacidade. A retirada de íons do recipiente, a infiltração e o escoamento conservam as quantidades de elementos e de solutos. |
| Geografia | Uma grade de 139 × 69 com bordas parciais compara volume e área à soma explícita das células. Ativar a rede térmica preserva a quantidade global de H₂O. |
| Determinismo | Aos 7.200 ticks, avanço manual e agendas com quadros de 30 e 120 FPS em 1×, 5× e 10× produziram os mesmos estoques e contadores. O [teste Godot](../tests/water_smoke.gd) comparou ar e água de dois mundos de 256² ao tick 1.800. Apenas um estava ligado à cena, com mudança de mapas, posição e zoom. |
| Persistência | As amostras binárias [0.9](../tests/fixtures/universe-0.9.bin) e [0.10](../tests/fixtures/universe-0.10.bin) receberam água, vapor e sal. Após gravar e carregar, os estoques e contadores hídricos, o total energético atmosférico e o balanço solar coincidiram com a execução contínua após outros 4.500 ticks. |

Os oito roteiros sem janela passaram no Godot 4.8 com a extensão Release. Foram exercitados o mundo, a mecânica, a térmica, a química, a persistência, a radiação, o ar e a água. O aviso do Windows sobre certificados raiz continuou no processo headless. Não houve acesso a serviços externos nesses ensaios. O diagnóstico de água foi exercitado nos nove modos. No mundo de 256² com o acréscimo deliberado de vapor, o primeiro intervalo reteve as gotas e o terceiro acumulou cerca de 14.115 kg de chuva. O caso gráfico de 4.096² não força supersaturação.

## Migração em tamanho real e rede fluvial

O [teste de migração no Godot](../tests/environment_upgrade.gd) usou cópias completas de duas bases SQLite, cada uma com duas revisões da seed 425729344589. A revisão 2 de 0.9 foi lida no tick 1.492 e a de 0.10 no tick 6.297 com 20 passos atmosféricos e 100 recipientes químicos. Ambas tinham quatro regiões térmicas e histórico solar. Após 600 ticks e publicação da revisão 3, a leitura hídrica e o relógio sobreviveram à recarga. A comparação SHA-256 dos quatro binários anteriores confirmou conteúdo idêntico. Os testes não usaram os universos pessoais.

A geografia de referência e o inventário inicial registraram aproximadamente **69.730.595.649.230 kg de água superficial** cada um. São duas leituras da mesma massa. O índice espacial contém 132.426 bacias ou trechos e 363.707 passagens. O [benchmark](../benchmarks/environment.cpp) contou a classe do receptor imediato de cada célula de rio no raster gerado.

| Destino | Células de origem |
|---|---:|
| Rio | 126.246 |
| Lago | 3.892 |
| Oceano | 173 |
| Classe seca | 931 |
| Saída do mapa | 46 |
| Total | 131.288 |

A [drenagem original](../engine/world/generation/hydrology.cpp) usa quatro vizinhos. O grafo de drenagem inclui leitos potenciais secos. A máscara fluvial exige acumulação suficiente e diferença entre nível de extravasamento e cota quantizada de até dois intervalos de 0,25 m. O classificador de lagos também verifica área, alimentação, profundidade e saída. Assim, seguir a drenagem pode atravessar uma depressão que falhou nesses filtros ou um lago que separa dois trechos classificados como rios. As 931 transições para seco são evidência de descontinuidade de classe, não uma contagem de bacias isoladas. A passagem física exige água e nível acima da soleira. Não houve pintura de canais nem adição de vazão permanente.

## Medições nativas

Google Benchmark em Release, três repetições por configuração, tempo mínimo solicitado de 0,2 s por repetição. Os números abaixo são tempos reais medianos por execução com mínimo e máximo. Construção do grafo, geração e carregamento ficam fora do laço. Ver [amostras completas](water-nativo.csv).

| Sistema | Intervalo ou cenário | Mediana | Mín–máx |
|---|---|---:|---:|
| Mecânica | 1 tick, um corpo | 0,329 µs | 0,326–0,330 µs |
| Química | 0,25 s, 100 recipientes | 17,55 µs | 17,54–18,00 µs |
| Radiação | 1 s, 4 regiões | 0,736 ms | 0,735–0,740 ms |
| Térmica | 1 s, 4 regiões | 1,438 ms | 1,319–1,451 ms |
| Ar | 5 s, 128² | 0,812 µs | 0,459–0,908 µs |
| Água | 10 s, 128² | 0,0164 ms | 0,0125–0,0181 ms |
| Ar e água | 10 s, 128² | 0,0170 ms | 0,0169–0,0174 ms |
| Ar | 5 s, 4.096² | 1,181 ms | 0,923–1,290 ms |
| Água | 10 s, 4.096² | 49,20 ms | 47,89–59,90 ms |
| Ar e água | 10 s, 4.096² | 52,05 ms | 51,38–53,07 ms |
| Todos | 600 ticks, 4.096² | 86,51 ms | 73,65–88,01 ms |

Água isolada mantém a coluna receptora e as mudanças de fase, sem chamar a mistura lateral do ar nem a rede solar. O par executa dois passos de ar por passo hídrico. O cenário completo inclui um corpo, quatro regiões ativas, 100 recipientes com água e sal e o scheduler normal. As amostras do último passo hídrico integrado ficaram entre 52,23 e 64,04 ms. O custo de uma atualização pode atrasar brevemente uma leitura da interface. P99 em intervalos curtos não descreve todas essas pausas. Os dados nativos foram colhidos antes da proteção adicional de vapor para películas no patamar de ebulição. O teste específico dessa condição passou na compilação final.

## Ensaio prolongado

Três execuções do caso ThreeDaysClosedCycle avançaram **15.552.000 ticks por rodada**, com 51.840 atualizações de ar e 25.920 de água, em um mundo pequeno de 16 × 8 células, duas colunas, uma região térmica ativa, água com sal e vapor adicional no início. O relógio processou a fila de cada hora simulada sem depender da espera em tempo real. Houve verificações horárias de não negatividade, balanços e estabilidade. Os três resultados finais coincidiram.

| Medida ao fim de 72 h | Resultado |
|---|---:|
| Resíduo de água | −0,00000553 kg |
| Resíduo de energia de ar e água | −36,70 J |
| Resíduo de energia relativo | −6,53 × 10⁻¹⁴ |
| Evaporação acumulada | 886,96 kg |
| Chuva acumulada | 44.916,90 kg |
| Sódio no solo e na superfície | 20 mol |

A chuva inclui o vapor inicial. A evaporação acumulada não precisa igualar a precipitação nesse intervalo. Nas [amostras do processo](water-days.csv), do primeiro registro após 0,3 s até o último, o conjunto residente variou em +64 a +68 KiB e a memória privada em +4 KiB. O máximo do processo nativo ficou abaixo de 6,2 MiB. Não se observou crescimento proporcional ao número de passos. O teste cobre três dias de tempo físico em poucos segundos reais. Não prova estabilidade de uma sessão gráfica de vários dias ou do mapa de 4.096² por esse período.

## Medições do Godot na versão final

C++ e extensão em Release, Windows x64, Godot 4.8 estável, OpenGL Compatibility, Intel Iris Xe. Mesmo enquadramento de 1.152 × 768, seed 425729344589 e 4.096² células da Etapa 09. Janela oculta e VSync desligada. Cada cenário teve 1 s de aquecimento e 4 s de amostra. Valores centrais são medianas das rodadas. A faixa mostra o mínimo e o máximo do FPS médio. O 1% low é o inverso da média das durações do 1% mais lento. A coluna P99 é o percentil 99 da duração dos quadros em ms.

| Cenário | FPS | Faixa | 1% low | ms/quadro | P99 ms | ticks/s | CPU % | MiB |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Sem regiões térmicas · livre | 1715,77 | 1694,36–1737,17 | 835,79 | 0,583 | 1,044 | 60,00 | 154,2 | 726,9 |
| Sem regiões térmicas · 120 | 120,02 | 120,02–120,02 | 115,55 | 8,332 | 8,514 | 60,01 | 63,3 | 727,2 |
| 4 regiões · livre | 1921,80 | 1788,19–2055,40 | 959,23 | 0,523 | 0,921 | 60,00 | 152,3 | 689,9 |
| 4 regiões · 120 | 120,02 | 120,02–120,02 | 115,70 | 8,332 | 8,544 | 60,01 | 29,2 | 685,2 |
| Câmera e zoom · 120 | 120,02 | 120,02–120,02 | 115,03 | 8,332 | 8,557 | 60,01 | 20,4 | 681,6 |
| Integrado 1× · 120 | 120,02 | 120,02–120,02 | 117,37 | 8,332 | 8,418 | 60,01 | 19,6 | 681,4 |
| Integrado 5× · 120 | 120,02 | 120,02–120,02 | 117,54 | 8,332 | 8,482 | 299,93 | 22,3 | 679,9 |
| Integrado 10× · 120 | 120,02 | 120,02–120,02 | 114,93 | 8,332 | 8,593 | 599,97 | 25,3 | 678,5 |

As regiões térmicas foram ativadas no centro. A câmera variou o zoom de 4 a 12 em deslocamento. O cenário integrado acrescentou 100 reservatórios químicos com água e sal, dissolução habilitada, uma perturbação de CO₂ no ar, um corpo mecânico de 10 kg, 1.000.000 kg de água e 50 mol de sal na bacia central. As duas rodadas desta tabela são da compilação final. Duas execuções preliminares com o mesmo cenário atingiram até 1.282,18 MiB. A medição de CPU usa tempo do processo dividido por tempo real, com 100% por núcleo lógico. Memória é o conjunto residente médio. A coleta do processo ocorre a cada 60 ms aproximadamente. A mudança de marcador pode incluir parte do aquecimento seguinte. O FPS livre em janela oculta não mede a frequência do monitor.

| Operação | Mediana | Faixa |
|---|---:|---:|
| Geração nativa, ms | 7572,90 | 7512,14–7633,66 |
| Até a primeira revisão, ms | 11601,61 | 11518,75–11684,48 |
| Salvamento, ms | 1995,92 | 1971,05–2020,80 |
| Carregamento, ms | 2580,05 | 2557,12–2602,97 |
| Revisão, bytes | 101647054 | 101646429–101647678 |
| Pico residente até carregar, MiB | 1268,48 | 1268,09–1268,87 |

A maior amostra de pico das duas rodadas finais foi **1268,87 MiB**. A meta de 3 GB foi atendida neste cenário. A escala de 10× registrou 598,59–601,34 ticks/s. Os dados de dispersão de todas as métricas estão nas [rodadas individuais](water-rodadas.csv). Cada execução verificou o tick, os dados solares, atmosféricos e hídricos do ponto selecionado e o número de reservatórios restaurados. [Ensaio](../tests/environment_render.gd) · [Medição do processo](../tests/measure_game.ps1)

Nos dois salvamentos da compilação final, os dez intervalos hídricos completos acumularam aproximadamente 798.388 kg de evaporação, 17.113.403 kg de infiltração e 59.836.561.562 kg de passagem entre bacias. Uma mesma parcela pode cruzar várias passagens. O resíduo hídrico foi +0,00118 kg em cerca de 6,98 × 10¹³ kg. O resíduo de energia variou de −103,23 a −90,88 J sobre cerca de 3,30 × 10¹⁹ J. Os ticks ao salvar variam com o tempo real da execução gráfica. Para testar igualdade entre execuções, os casos de determinismo usam um tick final fixo.

## Reprodução

Na raiz, carregue o [ambiente de compilação](../README.md). Use os presets de Release e os comandos abaixo no terminal configurado. O executável nativo usa as DLLs do ambiente MinGW. Os ensaios do Godot usam pastas próprias em build. A flag de medição seleciona a pasta de saída. A versão medida depende da extensão e do projeto executados.

~~~bat
cmake --build --preset core-release
ctest --preset core-release
cmake --build --preset release --target xy_integration
build\core-release\xy_benchmarks.exe "--benchmark_filter=ModuleStep|WaterStep|Integrated|AirStep" --benchmark_repetitions=3 --benchmark_min_time=0.2s
powershell -NoProfile -ExecutionPolicy Bypass -File tests/measure_water_days.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tests/measure_game.ps1 -EnvironmentModel water
powershell -NoProfile -ExecutionPolicy Bypass -File tests/measure_game.ps1 -EnvironmentModel water
python tests/environment_metrics.py water --runs 2
~~~

O [extrator de métricas](../tests/environment_metrics.py) gera o CSV no diretório de build. Os resultados valem para o equipamento e cenários indicados. As médias de FPS em janela oculta são úteis para comparar as etapas localmente. O custo das bacias depende do relevo e da quantidade de passagens. A meta de memória continua sujeita a novos ensaios com outros terrenos, mais regiões ativas e solutos amplamente distribuídos.
