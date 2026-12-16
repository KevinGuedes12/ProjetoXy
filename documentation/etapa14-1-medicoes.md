# Etapa 14.1 · Validação e desempenho

## Conferência dos blocos

| Marco | C++ em Release | Godot sem janela |
|---|---:|---:|
| Referência 0.14.0 antes das alterações | 121/121 | 11/11 |
| Interface e controle temporal | 122/122 | 12/12 |
| Consolidação e versão final | 128/128 | 13/13 |

Os roteiros locais sem janela registraram o aviso do Windows sobre leitura dos certificados raiz. Não usam a rede. As medições gráficas ocorreram com a versão comum do Godot em janela oculta. Foram preservadas as revisões de usuário. As simulações de erro usam repositórios independentes em build.

- [Interface](../tests/dock_smoke.gd). Seis taxas em pausa, tecla Espaço dentro e fora de um campo, Play/Pause, Esc nos dois estados, menu da barra, exclusividade e fechamento de painéis, configurações e limites da barra em 1.280 × 720, 800 × 600 e 540 × 480. O teste da câmera passou a localizar a própria barra, pois a área no canto superior esquerdo agora é navegável. No teste gráfico, uma altura inicial incorreta do laboratório foi corrigida com um novo cálculo ao mudar o tamanho mínimo.
- **Saída e recuperação**. O roteiro cria e salva uma cópia, confirma a preservação do original, verifica o aviso de descarte e testa publicação antes de voltar ao menu. Simula um nome inválido e torna indisponível o destino descartável antes de salvar e voltar. O mundo fica aberto com o erro. O [teste de persistência](../tests/persistence_smoke.gd) cobre autosave, versões, falha de leitura e restauração. Salvar e encerrar usa o mesmo caminho validado até a escolha final de fechar o processo.
- [Determinismo](../tests/consolidation_tests.cpp). Em cada seed de referência, 12.000 ticks em 24 × 16 células, com 1×, 2×, 4×, 10×, 50× e 100×, resultaram em estados iguais de clima, água, solo, biomas, energia e gases por coluna. O teste de mecânica cobre também cadências gráficas diferentes. O relógio de tempo real foi submetido a dois intervalos de 15 s a 100×. A fila admitiu 600 ticks, manteve o saldo ao pausar e consumiu os 600 na ordem correta. Os testes de tempo explícito preservam todos os passos.
- **Migração**. A [amostra 0.14.0](../tests/fixtures/universe-0.14.bin) foi produzida com a DLL anterior em uma pasta de teste. A leitura manteve o tick 4.236 e 25 mol de entrada de KNO₃. A retomada e uma cópia do estado permaneceram idênticas após 3.600 passos. Também foram exercitadas as amostras das versões 0.7 a 0.13 e a gravação atual no meio de uma janela de classificação.
- **Ambiente**. Foram conferidas a soma das pressões parciais, temperaturas positivas, massas de gases não negativas, conservação hídrica e energética, transporte de solutos e sedimentos, infiltração, congelamento e projeção de gelo, pH, argila e intemperismo. O teste de equilíbrio detectou e permitiu corrigir o sinal dos termos de protonação de carbonato e fosfato. O classificador manteve os 15 ambientes e a espera de 28 candidatos. O teste de água exige a confirmação da inundação, rejeita uma secagem interrompida e aceita a secagem persistente. As texturas recortadas foram comparadas byte a byte com o desenho contínuo.
- [Integração dos mapas](../tests/habitat_smoke.gd). Os testes de alteração artificial da água só começam após o levantamento natural de cada universo. Na primeira verificação das capturas foi identificada uma inversão dos parâmetros de escala do roteiro. A pesquisa foi refeita com conferência explícita de 10 m por célula e 20 m de profundidade contabilizada. Os resultados a seguir usam somente as execuções corrigidas.

## Condições naturais nas três seeds

Foram examinadas todas as 16.384 regiões de 32 × 32 células por universo de 4.096², no tick zero e após 36.000 ticks, equivalentes a dez minutos simulados. A aceleração usou um alvo exato de ticks. Cada região cobre 0,1024 km². A classificação usa os [perfis documentados](etapa14-1.md). Nenhum ensaio aqui estabelece a viabilidade de organismos.

| Seed | Físico no início | Físico aos 10 min | Faltou água líquida | Temperatura fora da faixa | Solo compatível | pH indeterminado |
|---|---:|---:|---:|---:|---:|---:|
| [425729344589](etapa14-1/potencial-425729344589-56.png) | 67,74% | 12.597 (76,89%) | 3.787 | 7 | 0 | 14.617 |
| [1739](etapa14-1/potencial-1739-56.png) | 80,57% | 13.946 (85,12%) | 2.438 | 0 | 0 | 15.241 |
| [832173](etapa14-1/potencial-832173-56.png) | 72,60% | 12.696 (77,49%) | 3.688 | 0 | 0 | 15.060 |

A última coluna e os fatores limitantes usam os resultados aos dez minutos. Os fatores podem coincidir. A falta de água líquida foi a principal restrição física. A presença de água é agregada e inclui poros. A mudança inicial reflete a evolução da hidrologia sobre o relevo gerado e não corresponde a uma tendência climática de longo prazo.

O [perfil de solo](etapa14-1/potencial-425729344589-57.png) não encontrou nenhuma região atendendo simultaneamente aos mínimos. N, P, S, K, Mg e Fe ficaram abaixo dos mínimos disponíveis nos três mundos. O Ca alcançou o limiar em 27, 37 e 54 regiões, respectivamente. Faltou histórico de 24 h em todos os casos. A concentração salina foi indeterminada em 14.372, 15.102 e 14.900 regiões. Há limitações químicas comprovadas no inventário modelado mesmo onde faltam dados. Por isso a categoria final de dados insuficientes teve zero regiões nas amostras. Um caso controlado verifica o estado indeterminado quando faltam apenas pH ou histórico. A fração geológica sem identificação, a ausência de um caminho de mobilização natural de N, P e S, e a especiação incompleta limitam as conclusões.

[Contagens por requisito e por perfil, incluindo o tick zero](habitabilidade-141.json)

## Estabilidade prolongada

O [ensaio anual](../tests/measure_environment_year.ps1) percorreu 365 dias simulados em 8 × 8 células, seed 590, a 60 Hz. A entrada controlada foi de 10⁶ kg de água e 125 mol de KNO₃. Não integra o levantamento natural. Foram 1.892.160.000 ticks, com conferência diária de gases secos, balanços de água, energia, sais, sedimentos e estado atmosférico. A janela consolidou no dia 360 e no dia 365 continha os doze períodos completos e cinco dias. O teste anual terminou em 79,00 s com outras atividades simultâneas, portanto esse tempo não mede o desempenho do mundo padrão.

| Verificação final | Resultado |
|---|---:|
| Resíduo relativo do inventário natural de água | −1,190 × 10⁻¹² |
| Resíduo relativo da energia hídrica e atmosférica | −1,481 × 10⁻¹² |
| Resíduo radiativo / radiação incidente | +6,462 × 10⁻¹⁴ |
| Pico residente do processo nativo | 6,21 MiB |

A memória privada permaneceu entre aproximadamente 1,57 e 1,67 MiB após o início. Não apareceu aumento progressivo neste caso. O teste de 72 horas com mais de uma coluna e os testes de circulação complementam o ano em uma coluna. Esses ensaios verificam estabilidade numérica do modelo, sem validar o clima contra medições de campo nem simular um ano no mundo inteiro.

[Marcos mensais](audit141-year.txt) · [Memória do processo](audit141-year.csv)

## Desempenho gráfico e temporal

Duas execuções Release x64 em Windows, Godot 4.8 com OpenGL Compatibility na Intel Iris Xe, 1.152 × 768, janela oculta, VSync desligada e limite de 120 FPS. A escolha de 120 é exclusiva do ensaio. O padrão ilimitado do jogo foi preservado. Usou-se o mundo de 4.096 × 4.096, seed 425729344589, quatro regiões térmicas ativas e vegetação em zoom 12. A câmera permaneceu parada. Não foram criados corpos nem recipientes extras. A barra ficou visível, com atualização de teste a cada 200 ms.

Cada execução começa em 1× e percorre os seis multiplicadores no mesmo mundo. Cada taxa tem 0,8 s de aquecimento e 7 s de coleta, exceto 1×, com 12 s para incluir uma atualização da água. O tempo físico inclui a espera pelo comando final de pausa. O FPS usa os quadros anteriores a esse comando. Pequenas diferenças em relação às taxas solicitadas incluem bordas das janelas e consumo do saldo agendado. A CPU soma os núcleos lógicos do processo, 100% por núcleo. O 1% low é o inverso da duração média do 1% mais lento. As tabelas usam medianas das duas rodadas, exceto onde se indica máximo.

| Pedido | FPS médio | 1% low | Ticks/s | Real × | CPU % | RAM média MiB | Pico máximo MiB |
|---|---:|---:|---:|---:|---:|---:|---:|
| 1× | 120,01 | 116,44 | 59,96 | 1,00 | 20,57 | 749,81 | 886,74 |
| 2× | 120,01 | 117,67 | 120,01 | 2,00 | 23,51 | 765,74 | 886,74 |
| 4× | 120,01 | 116,91 | 239,67 | 3,99 | 23,31 | 766,02 | 886,74 |
| 10× | 120,01 | 113,92 | 599,98 | 10,00 | 32,23 | 766,56 | 886,74 |
| 50× | 120,01 | 116,93 | 3003,02 | 50,05 | 73,63 | 767,65 | 886,74 |
| 100× | 120,27 | 116,98 | 5918,78 | 98,65 | 127,11 | 771,03 | 886,74 |

A leitura da barra mede o tempo até obter o relógio e atualizar os controles. A pausa mede o retorno da operação à interface. A fila é amostrada e pode ter sido maior entre amostras, até o limite de admissão. O valor final é o maior saldo observado ao pausar. O tempo limitado é a maior duração de parede cuja admissão foi reduzida por falta de capacidade.

| Pedido | P99 quadro ms | P95 leitura ms | Pausa máx. ms | Quadro máx. ms | Fila máx. ticks | Final ticks | Limitado s |
|---|---:|---:|---:|---:|---:|---:|---:|
| 1× | 8,52 | 0,09 | 0,09 | 8,84 | 0 | 0 | 0,000 |
| 2× | 8,44 | 0,09 | 0,10 | 8,92 | 1 | 1 | 0,000 |
| 4× | 8,49 | 0,10 | 0,09 | 8,87 | 2 | 4 | 0,000 |
| 10× | 8,45 | 0,09 | 0,11 | 11,97 | 6 | 6 | 0,000 |
| 50× | 8,45 | 0,12 | 0,09 | 8,72 | 37 | 15 | 0,000 |
| 100× | 8,43 | 0,14 | 73,26 | 8,88 | 600 | 565 | 0,184 |

A primeira implementação esperava a conclusão do trabalho físico para ler o relógio. A 100×, as duas primeiras rodadas registraram quadros de até 1.525,61 e 678,73 ms. Após a publicação independente de estados concluídos, as duas novas rodadas a 100× atingiram 97,48× e 99,81×. A pausa ainda pode aguardar o término de uma etapa física, até 73,26 ms neste ensaio. A renderização manteve cerca de 120 FPS. Os números incluem variabilidade da máquina, medem somente essas condições e não garantem esse ritmo com o laboratório aberto, mais regiões ativas ou gravações simultâneas. A meta de RAM inferior a 3 GB foi satisfeita.

### Tempos dos subsistemas

Valores em ms de relógio monotônico acumulados durante cada janela, exceto **Solo**, que mede a última rotina de equilíbrio e deposição dentro do total hídrico. O custo de solo não deve ser somado novamente. A instrumentação do scheduler só é ativada no ensaio. As janelas têm durações e quantidades de ticks diferentes. Consulte os números de chamadas no CSV.

| Pedido | Mecânica | Radiação | Térmica | Química | Atmosfera | Hidrologia | Clima | Solo | Biomas |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1× | 0,292 | 7,401 | 6,126 | 0,022 | 1,766 | 52,406 | 5,755 | 5,028 | 0,000 |
| 2× | 0,199 | 8,728 | 8,387 | 0,021 | 3,379 | 65,491 | 5,270 | 4,960 | 0,000 |
| 4× | 0,236 | 17,983 | 15,931 | 0,043 | 5,594 | 150,369 | 11,221 | 5,787 | 0,000 |
| 10× | 0,340 | 47,279 | 42,167 | 0,131 | 19,210 | 556,700 | 38,981 | 7,117 | 0,000 |
| 50× | 0,855 | 231,964 | 188,213 | 0,166 | 83,001 | 2918,867 | 202,594 | 7,314 | 0,000 |
| 100× | 1,432 | 440,750 | 323,711 | 0,152 | 141,285 | 5455,455 | 393,315 | 6,528 | 0,000 |

A reclassificação só ocorre de seis em seis horas simuladas. Nenhuma das janelas de navegação chegou a essa marca. O zero indica ausência de chamada. O custo da vegetação exibida está incluído nos tempos de quadro.

O [ensaio nativo Integrated](../benchmarks/environment.cpp) mediu separadamente a atualização de biomas numa cópia do estado de 4.096², com um corpo, quatro regiões térmicas e 100 recipientes químicos. Em [três repetições](integrado-141.csv), o lote de 600 ticks teve mediana de **77,94 ms**. Após os lotes, uma atualização de biomas por repetição levou **20,43 ms** de mediana, entre 20,14 e 20,53 ms. Essa primeira chamada inclui a cópia dos dados compartilhados, a inicialização dos níveis das bacias e uma amostra para a janela de 28 avaliações. O custo dessa chamada fica fora da medição do lote.

[Rodadas finais e chamadas por sistema](velocidades-141.csv) · [Diagnóstico anterior à correção](velocidades-141-antes.csv) · [Roteiro de medição](../tests/speed_render.gd) · [Extração](../tests/speed_metrics.py)

## Como reproduzir

Na raiz do projeto, abra o Prompt de Comando com as ferramentas locais preparadas na etapa 01. Os comandos abaixo usam as configurações de compilação existentes. Os roteiros de coleta anual e de velocidades atualizam os arquivos de medições correspondentes em documentation. A galeria de teste fica em build.

~~~bat
call .tools\ambiente.cmd
cmake --build --preset core-release
ctest --preset core-release
cmake --build --preset release --target xy_integration
powershell -NoProfile -ExecutionPolicy Bypass -File tests\measure_environment_year.ps1 -Name audit141
powershell -NoProfile -ExecutionPolicy Bypass -File tests\measure_game.ps1 -EnvironmentModel speed141
powershell -NoProfile -ExecutionPolicy Bypass -File tests\measure_game.ps1 -EnvironmentModel speed141
python tests\speed_metrics.py
build\core-release\xy_benchmarks.exe --benchmark_filter=Integrated --benchmark_repetitions=3 --benchmark_min_time=0.25s
if not exist build\galeria141 mkdir build\galeria141
"%GODOT_EXE%" --path "%CD%\game" --script "%CD%\tests\dock_smoke.gd" --max-fps 120 -- "%CD%\build\galeria141"
"%GODOT_EXE%" --path "%CD%\game" --script "%CD%\tests\habitat_smoke.gd" --max-fps 120 -- "%CD%\build\galeria141"
~~~

O argumento de destino das capturas ativa a pesquisa de 4.096² no roteiro de habitabilidade. Sem esse argumento, a verificação rápida usa 256². Consulte o [guia de execução](../README.md) para a preparação inicial e os demais testes do Godot.
