# Hidrologia e desempenho · 0.14.3 e 0.14.4

[Experimento anual](ano.md) · [Modelo físico e limites](../etapa14-4.md) · [Capturas](galeria.md)

## Reprodução de 24 horas em 4096 × 4096

Semente 425729344589, 10 m/célula, 100 m de profundidade, 132.426 bacias, 363.707 ligações. Os arquivos de [referência 0.14.3](referencia-143.txt) e [ensaio 0.14.4](hidrologia-144.txt) registram um dia inteiro de cada versão. A área inclui películas rasas em terrenos inicialmente secos. A coluna oceânica mede a maior distância absoluta da cota original, enquanto a última mede a maior diferença de carga entre faces oceânicas vizinhas, submersas e sem gelo.

| Tempo | Nova área 143 / 144, km² | Desvio oceânico 143 / 144, m | Diferença conectada 144, m |
|---|---:|---:|---:|
| 10 s | 3,2394 / 0 | 0,760 / 0,003 | 1,17×10⁻⁷ |
| 1 min | 8,4323 / 2,1292 | 2,725 / 0,034 | 1,31×10⁻⁷ |
| 10 min | 8,8108 / 5,0387 | 2,786 / 0,316 | 8,21×10⁻⁸ |
| 1 h | 6,4707 / 3,6545 | 1,848 / 1,070 | 2,94×10⁻⁷ |
| 24 h | 4,4624 / 2,7578 | 6,954 / 5,538 | 1,74×10⁻⁸ |

**Oceano.** No fechamento, o maior desvio de 5,538 m ocorreu na bacia 133. Ela tem zero faces marinhas compartilhadas. A classificação geográfica de oceano não garante continuidade hidráulica entre faces. O maior desnível observado nas faces líquidas abertas entre os marcos registrados foi 2,95×10⁻⁷ m ou menos. A origem geográfica, as margens discretizadas e o acúmulo local continuam influenciando a variação absoluta. A área oceânica com desvio acima de 1 m caiu de 197.700 para 33.100 m². A média absoluta ponderada por área aumentou de 0,01235 para 0,06609 m, com a infiltração em mais materiais. Não se conclui que todo desvio oceânico foi eliminado.

**Vale (2888, 952).** O fundo fica a 1.164,80 m e o extravasamento do relevo original a 1.220,75 m. A capacidade até essa cota é de aproximadamente 71,39 milhões de kg. A depressão recebeu 48,62 milhões de kg líquidos e sólidos combinados, chegando a 49,99 m de profundidade local, contra 53,65 m na referência. Há ligações com os trechos fluviais 24392 e 24457. A lâmina já atingia 37,63 m após 1 h, sem precipitação acumulada. O armazenamento cabe no relevo e o balanço fecha. Isso sustenta a interpretação de redistribuição hídrica. A rapidez do enchimento depende da discretização do canal e não está calibrada contra observações.

**Rios.** Na inicialização da 0.14.4 havia zero passagens de rio para margem seca acima da soleira por mais de 10⁻⁹ m. Após o primeiro transporte, 13.760 passagens tinham carga para transbordar no passo seguinte. A área inicialmente inundada aos 10 s desapareceu, mas não se impediu o extravasamento posterior. Os resíduos relativos finais de água e energia foram −1,22×10⁻¹⁵ e −6,87×10⁻¹⁶.

## Causas do pH ausente e dos mínimos nutricionais

Na [medição 14.1](../etapa14-1-medicoes.md), 44.918 de 49.152 regiões estavam sem pH aos dez minutos (91,39%). Destas, 44.374 estavam também sem salinidade determinada, indicador de ausência de solução nos poros. O catálogo atribuía permeabilidade apenas à areia. Havia ainda restrições de temperatura para tampões e recusa de silicatos. A permeabilidade aproximada dos outros materiais agora permite molhar os poros. O cálculo identifica explicitamente extrapolações recusadas e estimativas.

Medição atual com as três sementes em 4096², 20 m e 600 s, usando uma única bacia representativa por região. A versão anterior agregava as bacias. A alteração da unidade espacial limita a comparação direta. A [sondagem completa](regioes.txt) também avalia todas as bacias separadamente.

| Semente | pH ausente antes | pH ausente agora | Sem solução líquida agora | Perfil físico | Conjunto de nutrientes |
|---|---:|---:|---:|---:|---:|
| 425729344589 | 14.617 | 6.536 | 6.536 | 9.452 | 0 |
| 1739 | 15.241 | 4.007 | 4.007 | 12.144 | 0 |
| 832173 | 15.060 | 5.384 | 5.384 | 10.789 | 0 |
| Total | 44.918 | 15.927 | 15.927 | 32.385 | 0 |

A fração sem pH caiu para 32,40% das bacias representativas. Os dez minutos antecedem o primeiro passo horário de intemperismo acessório e trocas gasosas. A inicialização não fornece nitratos e o N₂ não satisfaz a exigência de N reativo. Nenhuma das 300.152 bacias avaliadas individualmente reuniu os sete mínimos de nutrientes nessa leitura. O [ensaio anual e as duas semanas independentes](ano.md) mostram a evolução após a primeira hora.

## Benchmark gráfico

Godot 4.8, Windows x64, i5-1235U, Iris Xe, 100 m, semente 425729344589. Uma janela de 3 s após 0,5 s de aquecimento por modo, limite gráfico de 90 FPS. RAM média e FPS foram amostrados no modo visual, CPU e velocidade máxima em Turbo. O pico do processo inclui geração, gravação e recarga. CPU de 100% equivale a um processador lógico. A duração por dia é **projeção** de 5.184.000 ticks divididos pela velocidade medida, não uma cronometragem de 24 h. Os links nas linhas levam às medições. As versões foram medidas em sessões distintas, sem controle de frequência do processador ou repetições estatísticas.

| Dimensão e versão | RAM MiB | Pico MiB | CPU % | FPS | Ticks/s visual | Ticks/s Turbo | s/dia projetados | Save MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| [256² · 0.14.3](v143/256x256x100.json) | 340,8 | 365,7 | 109,8 | 90,1 | 3.593 | 1.656.550 | 3,13 | 0,40 |
| [256² · 0.14.4](v144-final/256x256x100.json) | 345,5 | 368,1 | 112,7 | 90,0 | 3.606 | 1.707.701 | 3,04 | 0,42 |
| [512² · 0.14.3](v143/512x512x100.json) | 272,3 | 302,9 | 119,5 | 90,0 | 3.605 | 733.100 | 7,07 | 1,60 |
| [512² · 0.14.4](v144-final/512x512x100.json) | 279,6 | 308,7 | 111,8 | 90,0 | 3.608 | 575.124 | 9,01 | 1,73 |
| [1024² · 0.14.3](v143/1024x1024x100.json) | 294,9 | 347,7 | 141,6 | 90,0 | 3.605 | 303.849 | 17,06 | 5,88 |
| [1024² · 0.14.4](v144-final/1024x1024x100.json) | 301,0 | 356,8 | 153,8 | 90,0 | 3.584 | 280.216 | 18,50 | 6,25 |
| [4096² · 0.14.3](v143/4096x4096x100.json) | 775,9 | 1.441,1 | 181,3 | 86,0 | 3.599 | 9.297 | 557,62 | 103,46 |
| [4096² · 0.14.4](v144-final/4096x4096x100.json) | 833,0 | 1.537,0 | 230,5 | 85,4 | 3.586 | 8.957 | 578,78 | 104,94 |

Variação do Turbo frente à 0.14.3, em ordem crescente de dimensão, de +3,1%, -21,5%, -7,8%, -3,7%. A versão de 4096² atingiu pico de aproximadamente 1,50 GiB, abaixo de 3 GB. Os modelos adicionais, a maior fração de poros com água, o transporte de mais espécies, os índices e a passagem marinha têm custo. A maior regressão ocorreu em 512². A economia de visitas não se converte linearmente em menor tempo.

## Custo dos subsistemas

Tempo acumulado em ms durante a janela de Turbo. Um zero pode indicar que a janela não alcançou o próximo evento do scheduler. O percentual de água usa a soma dos tempos instrumentados. Inclui o trabalho de poros e transporte de sedimentos. A geoquímica é uma etapa horária separada.

| Dimensão e versão | Mecânica | Radiação | Térmica | Química | Atmosfera | Água | Clima | Biomas | Geoquímica | Água % |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| [256² · 0.14.3](v143/256x256x100.json) | 5,9 | 5,9 | 9,0 | 3,4 | 54,2 | 2.663,0 | 204,1 | 0,232 | — | 90,4 |
| [256² · 0.14.4](v144-final/256x256x100.json) | 5,8 | 5,7 | 8,6 | 3,2 | 49,0 | 2.664,0 | 173,3 | 0,732 | 37,8 | 90,4 |
| [512² · 0.14.3](v143/512x512x100.json) | 2,3 | 2,2 | 3,5 | 1,3 | 80,1 | 2.630,4 | 269,9 | 0,306 | — | 88,0 |
| [512² · 0.14.4](v144-final/512x512x100.json) | 2,2 | 2,0 | 3,1 | 1,2 | 72,5 | 2.606,9 | 252,4 | 0,717 | 47,0 | 87,2 |
| [1024² · 0.14.3](v143/1024x1024x100.json) | 1,1 | 1,1 | 1,5 | 0,652 | 139,9 | 2.406,0 | 450,8 | 0,000 | — | 80,2 |
| [1024² · 0.14.4](v144-final/1024x1024x100.json) | 1,1 | 1,0 | 1,4 | 0,561 | 132,0 | 2.393,2 | 416,7 | 0,000 | 55,3 | 79,7 |
| [4096² · 0.14.3](v143/4096x4096x100.json) | 0,059 | 0,043 | 0,068 | 0,035 | 101,4 | 2.607,5 | 307,6 | 0,000 | — | 86,4 |
| [4096² · 0.14.4](v144-final/4096x4096x100.json) | 0,057 | 0,039 | 0,055 | 0,030 | 88,4 | 2.664,5 | 255,0 | 0,000 | 0,000 | 88,6 |

O valor histórico de 70,7% não é uma constante. Nestas janelas de 4096², a hidrologia ocupou 86,4% e 88,6%. A passagem geoquímica não ocorreu nos três segundos do Turbo de 4096². Na execução longa anterior à otimização final, 24 chamadas somaram 13,41 s.

## Ligações e atividade

A base da 0.14.3 é reconstruída pelo número de chamadas multiplicado pelo total de faces, sob o regime sem subdivisão por tempestade da amostra. Na 0.14.4, os contadores registram faces candidatas enviadas ao cálculo, incluindo propostas depois recusadas. A varredura dedicada ao equilíbrio marinho aparece separadamente. As bacias adormecidas foram contadas ao final da janela, em tempos simulados diferentes.

| Dimensão e versão | Chamadas | Todas as faces | Processadas | Passagem marinha | Adormecidas | Bacias | Economia de visitas % |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| [256² · 0.14.3](v143/256x256x100.json) | 8.313 | 9.402.003 | 9.402.003 | 0 | 67 | 434 | 0,0 |
| [256² · 0.14.4](v144-final/256x256x100.json) | 8.569 | 9.691.539 | 1.394.671 | 0 | 94 | 434 | 85,6 |
| [512² · 0.14.3](v143/512x512x100.json) | 3.679 | 15.146.443 | 15.146.443 | 0 | 207 | 1.552 | 0,0 |
| [512² · 0.14.4](v144-final/512x512x100.json) | 2.886 | 11.881.662 | 2.899.593 | 643.578 | 297 | 1.552 | 75,6 |
| [1024² · 0.14.3](v143/1024x1024x100.json) | 1.525 | 16.474.575 | 16.474.575 | 0 | 1.056 | 4.135 | 0,0 |
| [1024² · 0.14.4](v144-final/1024x1024x100.json) | 1.406 | 15.189.018 | 5.741.356 | 3.633.104 | 1.213 | 4.135 | 62,2 |
| [4096² · 0.14.3](v143/4096x4096x100.json) | 47 | 17.094.229 | 17.094.229 | 0 | 57.606 | 132.426 | 0,0 |
| [4096² · 0.14.4](v144-final/4096x4096x100.json) | 45 | 16.366.815 | 4.412.782 | 537.210 | 64.224 | 132.426 | 73,0 |

## Referência com o mesmo modelo físico

O [ensaio nativo pareado](fronteira.txt) inicia mundos iguais na 0.14.4, usa quatro threads e executa 600 segundos simulados em cada modo. O primeiro percorre todas as ligações. O segundo usa a fronteira. Os quatro pares reproduziram exatamente o estado hídrico completo, as massas atmosféricas e o estado climático. A passagem marinha é comum aos dois. Os tempos são uma observação por tamanho, na mesma ordem, com construção do índice incluída.

| Lado | Todas | Fronteira | Marinhas por modo | Fluxo completo ms | Fluxo ativo ms | Total completo ms | Total ativo ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 256 | 67.860 | 27.513 | 0 | 7,52 | 3,99 | 16,22 | 12,64 |
| 512 | 247.020 | 108.305 | 13.380 | 25,91 | 20,30 | 58,97 | 52,67 |
| 1024 | 648.180 | 303.161 | 155.040 | 50,25 | 48,37 | 119,24 | 114,32 |
| 4096 | 21.822.420 | 5.862.755 | 716.280 | 2.205,18 | 2.164,53 | 3.899,32 | 3.804,28 |

Em 4096², a fronteira evitou 73,13% das propostas e reduziu o tempo total medido em cerca de 2,4%. A vantagem temporal é pequena em relação à variação de carga entre execuções. A série de 24 h e o ano foram concluídos antes do último ajuste de desempenho. Seus tempos brutos e contadores antigos ficam nos arquivos originais, sem serem misturados à tabela final. A pasta **v144** contém a primeira medição preliminar, anterior à otimização. As medições finais estão em **v144-final**.

## Validação e repetição

[Resultados dos testes](testes.txt). Passaram 155 casos do CTest e 17 roteiros do Godot, incluindo continuidade de mundos 0.14.3, recarga, retorno subterrâneo, adsorção, degelo, carga, energia, mapas e inspeção. Os testes controlados usam inventários separados. O Godot em modo sem janela registrou aviso de acesso ao armazenamento de certificados do Windows. Os ensaios locais terminaram sem falha de script.

Para repetir com as ferramentas locais configuradas, execute **xy_survey.exe 4096 compare** para a comparação ou **xy_survey.exe 4096** para as três sementes. Para o vale, use **xy_headless.exe 4096 86400 4 normal 2888 952**. Os executáveis ficam em **build/core-release**. O [benchmark gráfico](../../tests/worlds_benchmark.ps1) aceita a pasta de saída e os quatro casos de 100 m. Os mapas são gerados pelo [roteiro do Godot](../../tests/cycles_smoke.gd).
