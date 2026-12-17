# Um ano natural na 0.14.4

**Nenhuma das 434 bacias satisfez simultaneamente o perfil de solo nos nove marcos.** A quantidade de locais fisicamente compatíveis oscilou entre 0 e 400. A falta de nitrogênio reativo persistiu mesmo com transporte de N₂ dissolvido. Na semente principal, as reservas expostas de K e Mg eram nulas. A composição e o contato com água limitaram a mobilização dos demais elementos. O resultado se refere aos requisitos deste modelo e às observações amostradas.

[Resultados completos por marco](ano.txt) · [Outras sementes](sementes.txt) · [Auditoria de conservação](balancos.txt) · [Modelos e unidades](../etapa14-4.md)

## Ensaio realizado

Mundo 256 × 256, 100 m de profundidade, 10 m por célula, semente 425729344589, 60 ticks/s. O executável nativo usou Turbo com um trabalhador, sem intervenções, adição de compostos ou atalhos sazonais. O ano do motor tem 365,2422 dias de 86.400 s. O primeiro tick que completa o ano foi 1.893.415.565, a 31.556.926,0833 s, cerca de 3,3 ms após a fronteira contínua. Tempo real medido de 1.641,87 s, aproximadamente 27 min 22 s. A última atualização química ocorreu a 31.554.000 s. A fração de hora restante pertence ao próximo período do scheduler.

## Distribuição de água

Milhões de kg. Líquido e gelo são superficiais. Poros incluem água do solo em ambas as fases. Precipitação e evaporação são fluxos acumulados e ficam fora da soma dos seis reservatórios. Valores pequenos podem arredondar para zero.

| Marco | Líquido | Gelo | Poros | Subsolo | Nuvens | Vapor | Chuva acumulada | Evaporação acumulada |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Início | 170,333 | 0,000 | 0,000 | 0,000 | 0,000 | 347,687 | 0,000 | 0,000 |
| 1 h | 81,295 | 0,000 | 88,849 | 0,183 | 0,000 | 347,693 | 0,000 | 0,006 |
| 24 h | 14,915 | 0,000 | 150,189 | 5,139 | 0,000 | 347,777 | 0,000 | 0,090 |
| 7 d | 11,958 | 0,000 | 128,081 | 29,752 | 0,000 | 348,230 | 0,000 | 0,543 |
| 30 d | 6,640 | 0,000 | 212,351 | 62,037 | 0,513 | 236,479 | 112,231 | 1,536 |
| 90 d | 0,341 | 54,037 | 309,858 | 123,929 | 0,513 | 29,342 | 323,236 | 5,403 |
| 180 d | 0,001 | 71,384 | 269,393 | 159,271 | 0,512 | 17,460 | 340,136 | 10,420 |
| 360 d | 1,346 | 7,956 | 320,268 | 167,332 | 0,512 | 20,606 | 340,136 | 13,566 |
| Fim | 1,309 | 7,902 | 320,324 | 167,342 | 0,512 | 20,632 | 340,136 | 13,593 |

O total permaneceu em cerca de 518,021 milhões de kg. A água subterrânea veio da percolação, sem descarga de nascente nesta semente. A redução do vapor e a retenção de 167,34 milhões de kg no subsolo indicam um reservatório de longa permanência. A chuva acumulada não aumentou entre 180 dias e o fim. Um único ano não estabelece um ciclo periódico nem valida o clima real. A ausência de escoamento lateral profundo pode acentuar a retenção.

## Atmosfera e temperatura

A temperatura superficial é o mínimo, a média e o máximo espaciais nas 64 regiões, em °C, no instante indicado. A umidade relativa é uma média espacial. As massas dos gases estão em milhões de kg. O vapor é o mesmo do quadro anterior.

| Marco | T mín / média / máx | UR % | N₂ | O₂ | Ar | CO₂ | H₂O |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Início | 13,9 / 14,5 / 15,3 | 49,0 | 49.851,033 | 15.274,286 | 850,356 | 42,124 | 347,687 |
| 1 h | 16,3 / 18,0 / 19,3 | 49,0 | 49.851,033 | 15.274,286 | 850,356 | 42,124 | 347,693 |
| 24 h | 20,1 / 23,7 / 26,0 | 52,9 | 49.851,032 | 15.274,286 | 850,356 | 42,124 | 347,777 |
| 7 d | 17,8 / 21,7 / 24,4 | 67,9 | 49.851,031 | 15.274,286 | 850,356 | 42,124 | 348,230 |
| 30 d | 5,5 / 8,3 / 10,5 | 99,5 | 49.851,029 | 15.274,286 | 850,356 | 42,124 | 236,479 |
| 90 d | -21,6 / -18,4 / -16,4 | 99,6 | 49.851,026 | 15.274,286 | 850,356 | 42,123 | 29,342 |
| 180 d | -16,1 / -12,3 / -8,5 | 57,5 | 49.851,030 | 15.274,286 | 850,356 | 42,124 | 17,460 |
| 360 d | -1,1 / 2,6 / 5,4 | 17,3 | 49.851,030 | 15.274,286 | 850,356 | 42,124 | 20,606 |
| Fim | 1,2 / 6,0 / 9,2 | 18,2 | 49.851,030 | 15.274,286 | 850,356 | 42,124 | 20,632 |

Ao fim, havia 3.010,09 kg de N₂ e 214,66 kg de CO₂ de origem atmosférica nas fases aquosas. A composição regional e os fluxos respondem à pressão parcial e à temperatura. Abaixo do ponto de fusão, o perfil físico falhou por temperatura em todas as bacias aos 90 e 180 dias.

## Química e habitabilidade

Os quatro estados do pH seguem a ordem indeterminado, calculado, estimado e fora do domínio. A distribuição usa mínimo, mediana superior e máximo das leituras válidas. A disponibilidade mostra quantas bacias atingiram 10⁻⁹ mol/m² por elemento, na ordem C, H, O, N, P, S, K, Ca, Mg, Fe. Para C, H e O este é somente um indicador de comparação. O perfil herdado exige o limiar de N até Fe. A última dupla de colunas indica bacias compatíveis em cada perfil.

| Marco | Estados do pH | pH mín / med / máx | Disponibilidade por elemento | Físico | Solo |
| --- | ---: | ---: | ---: | ---: | ---: |
| Início | 434 / 0 / 0 / 0 | — | 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 / 0 | 255 | 0 |
| 1 h | 95 / 4 / 335 / 0 | 6,38 / 6,41 / 6,59 | 258 / 318 / 318 / 0 / 0 / 0 / 0 / 0 / 0 / 0 | 335 | 0 |
| 24 h | 94 / 3 / 337 / 0 | 4,24 / 5,68 / 5,80 | 277 / 323 / 321 / 0 / 0 / 0 / 0 / 0 / 0 / 0 | 320 | 0 |
| 7 d | 94 / 4 / 336 / 0 | 4,38 / 5,54 / 5,64 | 284 / 325 / 325 / 0 / 0 / 0 / 0 / 0 / 0 / 0 | 318 | 0 |
| 30 d | 14 / 0 / 420 / 0 | 4,90 / 5,49 / 9,72 | 378 / 409 / 407 / 0 / 0 / 0 / 0 / 0 / 0 / 0 | 400 | 0 |
| 90 d | 14 / 0 / 420 / 0 | 5,37 / 5,44 / 7,84 | 380 / 415 / 413 / 0 / 0 / 0 / 0 / 0 / 0 / 0 | 0 | 0 |
| 180 d | 238 / 0 / 196 / 0 | 5,12 / 5,44 / 5,63 | 157 / 188 / 185 / 0 / 0 / 0 / 0 / 0 / 0 / 0 | 0 | 0 |
| 360 d | 352 / 0 / 82 / 0 | 5,11 / 5,44 / 5,63 | 63 / 78 / 78 / 0 / 0 / 0 / 0 / 0 / 0 / 0 | 68 | 0 |
| Fim | 354 / 0 / 80 / 0 | 4,79 / 5,44 / 5,63 | 62 / 77 / 77 / 0 / 0 / 0 / 0 / 0 / 0 / 0 | 69 | 0 |

No fim, 365 bacias ficaram abaixo do mínimo de água líquida, 354 ficaram sem pH determinado e todas excederam a amplitude térmica histórica do perfil de solo. Das 80 com pH estimado, 45 ultrapassaram a amplitude química permitida. Limitações podem coincidir. A análise conjunta usa a mesma bacia em cada instante. Não combina bacias ou estações diferentes. Os arquivos brutos trazem em **mol** o potencial por elemento, em **inventory** o inventário reativo total incluindo as fases aquosas e em **failed** e **missing** as contagens por fator na ordem de [habitat.hpp](../../engine/environment/habitat.hpp).

## Material, biomas potenciais e memória

Os biomas representam as 64 regiões climáticas. O material alterado contabiliza minerais acessórios fragmentados ou dissolvidos diretamente na rocha. Erosão e depósito são os grãos dos cinco materiais superficiais. A memória é do processo nativo, incluindo leituras de controle, em MiB.

| Marco | Biomas potenciais | Alterado, g | Erosão, kg | Depósito, kg | RAM | Pico |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Início | Pântano 64 | 0,000 | 0,00 | 0,00 | 8,59 | 9,01 |
| 1 h | Pântano 64 | 0,000 | 35.729,96 | 35.133,83 | 9,12 | 9,12 |
| 24 h | Pântano 64 | 0,101 | 39.959,69 | 39.959,61 | 9,62 | 13,80 |
| 7 d | Pântano 64 | 0,626 | 40.022,45 | 40.022,44 | 9,68 | 14,00 |
| 30 d | Floresta temperada 3, Pântano 61 | 2,041 | 60.792,14 | 60.791,29 | 9,65 | 14,11 |
| 90 d | Floresta temperada 64 | 5,878 | 99.747,44 | 99.747,30 | 9,83 | 14,13 |
| 180 d | Tundra 64 | 10,646 | 102.911,05 | 102.911,05 | 9,83 | 14,16 |
| 360 d | Tundra 64 | 15,495 | 103.258,96 | 103.258,95 | 9,84 | 14,19 |
| Fim | Tundra 64 | 15,588 | 103.264,60 | 103.264,60 | 9,93 | 14,32 |

O processo cresceu 1,34 MiB entre a inicialização e o fim. A variação entre o dia 30 e o fechamento foi de 0,29 MiB. A classificação regional passou de pântano para floresta temperada e depois tundra. São rótulos condicionados pelo histórico climático, sem organismos ou sucessão biológica.

## Conservação e continuidade

Máximos absolutos nos nove marcos do ano, antes do arredondamento das tabelas.

| Verificação | Maior resíduo |
|---|---:|
| Água, relativo | 3.593e-14 |
| Energia térmica com trocas de contorno, relativo | 3.018e-13 |
| Gases secos somando ar e água, relativo | 2.097e-14 |
| Dez elementos, relativo com piso de 1 mol | 3.593e-14 |
| Eletroneutralidade em soluções resolvidas, eq/kg | 4.338e-17 |

A leitura dos 14 arquivos após o instante inicial validou massa por fórmula mineral, por material transportado, água, gases e energia. O balanço elementar soma matriz ativa identificada, detritos, minerais, soluções, adsorção, solvente e gases. O material profundo imutável e frações sem fórmula ficam fora dessa projeção. O campo **transfer_error_kg** soma os resíduos de água, gases secos e sedimentos. As fórmulas minerais são conferidas separadamente para impedir cancelamento de erros entre compostos. A medição anual precedeu a última otimização do índice de faces. Após essa mudança, os três mundos foram recalculados até 1 h e 24 h. As seis comparações reproduziram exatamente o estado hídrico completo, massas atmosféricas, clima e biomas. A série anual não foi repetida do zero após a otimização.

## Outros mundos naturais

No dia 7, com o mesmo tamanho e profundidade, os resultados variaram conforme a semente.

| Semente | Bacias | Físico compatível | Solo compatível | P, K, Ca, Mg e Fe acima do limiar | Recarga, kg | Retorno, kg |
|---|---:|---:|---:|---|---:|---:|
| 1739 | 109 | 109 | 0 | 0 / 8 / 7 / 7 / 0 | 0,096 | 0 |
| 832173 | 473 | 265 | 0 | 36 / 20 / 51 / 35 / 39 | 2.319.342,48 | 4.453,03 |

Em 832173 houve liberação de fósforo, ferro e retorno de água subterrânea. As duas sementes ficaram sem N reativo e S acima do limiar. A coexistência dos recursos, a temperatura ao longo das estações e a reserva líquida são os principais pontos a investigar antes de introduzir organismos.

## Reprodução local

Com as ferramentas locais preparadas, em um terminal CMD na raiz, escolha uma pasta nova para guardar os pontos de controle.

```bat
call .tools\ambiente.cmd
cmake --build --preset core-release --target xy_annual xy_survey xy_headless xy_tests
build\core-release\xy_annual.exe 425729344589 366 build\repeticao144
build\core-release\xy_annual.exe 1739 7 build\repeticao144
build\core-release\xy_annual.exe 832173 7 build\repeticao144
build\core-release\xy_annual.exe --audit build\repeticao144
ctest --preset core-release
```

O argumento 366 é um teto em dias. O executável encerra no limite exato do calendário. Os dados binários permanecem locais em **build/cycle144**. Os resultados legíveis estão vinculados acima.
