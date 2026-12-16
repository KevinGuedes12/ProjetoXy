# Etapa 10 · 0.10.0

Passaram **96/96 testes C++ Release** em 3,53 s, incluindo os 89 casos anteriores. A asserção da versão corrente no teste solar acompanha a versão do gravador. Os [sete casos novos](../tests/air_tests.cpp) verificam gases, hidrostática, umidade, repouso, difusão, energia, contato térmico, determinismo, leitura legada e continuidade. O [teste headless](../tests/air_smoke.gd) passou com a extensão real. Neste ambiente o Godot sem janela registrou falha de leitura dos certificados do Windows. Os testes locais não usam rede.

Uma cópia do universo 0.9 da medição anterior foi aberta no tick 1.492, com quatro regiões térmicas, radiação acumulada e atmosfera sem passos retroativos. Ao publicar a revisão 3, os SHA-256 das revisões 1 e 2 permaneceram iguais. O teste pequeno usa uma [revisão 0.9 real](../tests/fixtures/universe-0.9.bin).

O [benchmark nativo](../benchmarks/environment.cpp) mediu a atualização isolada de 5 s simulados em três repetições, mínimo de 0,2 s por repetição. Tempo real por chamada, sem geração nem renderização.

| Mundo | Colunas | Mediana µs | Mín–máx µs |
|---|---:|---:|---:|
| 128² | 16 | 0,970 | 0,677–0,999 |
| 4.096² | 16.384 | 1.166 | 982–1.168 |

Na primeira série o relógio em 5× chegou a cerca de 256 ticks/s. O processo da simulação agora dispensa a espera adicional enquanto há ticks pendentes. As duas rodadas abaixo são posteriores ao ajuste. A repetição longa e os custos combinados com água estão nas [medições da etapa seguinte](etapa11-medicoes.md).

## Medições do Godot

C++ e extensão em Release, Windows x64, Godot 4.8 estável, OpenGL Compatibility, Intel Iris Xe. Mesmo enquadramento de 1.152 × 768, seed 425729344589 e 4.096² células da Etapa 09. Janela oculta e VSync desligada. Cada cenário teve 1 s de aquecimento e 4 s de amostra. Valores centrais são medianas das rodadas. A faixa mostra o mínimo e o máximo do FPS médio. O 1% low é o inverso da média das durações do 1% mais lento. A coluna P99 é o percentil 99 da duração dos quadros em ms.

| Cenário | FPS | Faixa | 1% low | ms/quadro | P99 ms | ticks/s | CPU % | MiB |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Sem regiões térmicas · livre | 1710,07 | 1693,43–1726,71 | 885,47 | 0,585 | 0,986 | 60,00 | 152,6 | 561,1 |
| Sem regiões térmicas · 120 | 120,02 | 120,02–120,02 | 116,23 | 8,332 | 8,549 | 59,89 | 58,7 | 555,3 |
| 4 regiões · livre | 1857,97 | 1856,37–1859,57 | 994,71 | 0,538 | 0,910 | 59,99 | 153,7 | 508,4 |
| 4 regiões · 120 | 120,02 | 120,02–120,03 | 116,68 | 8,332 | 8,451 | 60,14 | 30,5 | 506,6 |
| Câmera e zoom · 120 | 120,02 | 120,02–120,03 | 116,25 | 8,332 | 8,524 | 59,89 | 24,3 | 502,9 |
| Integrado 1× · 120 | 120,02 | 120,02–120,02 | 117,26 | 8,332 | 8,494 | 60,13 | 23,2 | 502,6 |
| Integrado 5× · 120 | 120,02 | 120,02–120,02 | 116,52 | 8,332 | 8,537 | 299,42 | 23,2 | 500,7 |
| Integrado 10× · 120 | 120,02 | 120,02–120,02 | 116,63 | 8,332 | 8,498 | 601,47 | 20,0 | 499,5 |

As regiões térmicas foram ativadas no centro. A câmera variou o zoom de 4 a 12 em deslocamento. O cenário integrado acrescentou 100 reservatórios químicos com água e sal, dissolução habilitada e uma perturbação de CO₂ no ar. A medição de CPU usa tempo do processo dividido por tempo real, com 100% por núcleo lógico. Memória é o conjunto residente médio. A coleta do processo ocorre a cada 60 ms aproximadamente. A mudança de marcador pode incluir parte do aquecimento seguinte. O FPS livre em janela oculta não mede a frequência do monitor.

| Operação | Mediana | Faixa |
|---|---:|---:|
| Geração nativa, ms | 7447,97 | 7305,89–7590,06 |
| Até a primeira revisão, ms | 10278,47 | 10076,61–10480,32 |
| Salvamento, ms | 2086,78 | 1791,17–2382,40 |
| Carregamento, ms | 1275,50 | 1234,16–1316,85 |
| Revisão, bytes | 97977630 | 97977501–97977758 |
| Pico residente até carregar, MiB | 744,50 | 743,98–745,03 |

A maior amostra de pico foi **745,03 MiB**. A meta de 3 GB foi atendida neste cenário. A escala de 10× registrou 601,36–601,58 ticks/s. Os dados de dispersão de todas as métricas estão nas [rodadas individuais](air-rodadas.csv). Cada execução verificou o tick, os dados solares e atmosféricos e o número de reservatórios restaurados. [Ensaio](../tests/environment_render.gd) · [Medição do processo](../tests/measure_game.ps1)
