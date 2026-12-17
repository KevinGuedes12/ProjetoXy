# Ensaios da 0.15.3 e parecer para 15.4

[Guia do laboratório e fundamentos](../etapa15-3.md) · [45 observações](ensaios.tsv) · [35 medições de desempenho](desempenho.tsv) · [Controles](controle.txt) · [Registro de testes](testes.txt)

**Conclusão** — A célula consegue captar substratos, gerar e consumir ATP, competir, liberar produtos e acrescentar DPPC à membrana. Nenhum dos três ensaios com glicose manteve uma membrana íntegra durante a primeira hora. A causa registrada foi tensão da bicamada. Tanto a manutenção prolongada quanto a formação de vida autônoma continuam em aberto.

## O que foi medido

Os [experimentos](../../benchmarks/metabolism.cpp) executaram individualmente 2.419.200 passos de 0,25 s por cenário, com medições em 0, 0,25, 1, 4, 20 e 60 s, 1 h, 24 h e 7 dias. Os acumuladores de uma célula rompida ficam congelados e seu conteúdo passa ao banho. Os tempos posteriores à ruptura contam como observação do estado final. Não correspondem a atividade da rede.

Os ensaios de bancada usam uma célula de 5 µm, 298,15 K, 6 pL de meio e 56 mM NaCl externos. O citoplasma começa com 50 mM de NaCl (48 na síntese), 0,75 mM ADP, 0,08 mM AMP, 0,6 mM NAD⁺, 1,2 mM HPO₄²⁻ e 1,6 mM H₂PO₄⁻. Começa sem ATP. Todos incluem os contraíons da [arquitetura celular](../etapa15-2.md). Os transportadores da 0.15.2 são glicose facilitada, canal e bomba de Na⁺ com capacidade 0,12. As redes têm capacidade 1.

- **Aeróbio** recebe 0,65 mM de glicose, 0,25 mM de O₂ e tampão externo de 0,18 mM HPO₄²⁻ e 0,24 mM H₂PO₄⁻.
- **Sem oxigênio** recebe a mesma glicose e não recebe o tampão externo. É um teste de fermentação e acidificação. A diferença de duração em relação ao aeróbio não pode ser atribuída apenas ao O₂.
- **Síntese** parte do aeróbio e habilita todas as vias. Adiciona ao interior 0,3 mM de glicerol, 0,6 de palmitato, 0,3 de fosfocolina, 0,5 de glicina, 0,3 de uridina, 0,3 de aspartato e 0,2 de amônio.
- **Sem glicose** não recebe glicose, O₂ ou tampão externos. Ainda tem ADP e AMP iniciais.
- **Natural** usa a primeira coleta de superfície disponível na varredura de um mundo 256 × 256 com semente 425729344589, 100 µL, temperatura local e célula sem sal adicionado, nutrientes ou cofatores. A rede e os transportadores são experimentais. A cada 10 s o ensaio realiza contato com a água e a coluna de ar. O cenário longo mantém o restante do mundo estacionário. A execução conjunta com hidrologia e Turbo é testada separadamente em período curto.

### Primeiros 60 segundos

Valores em amol. Glicose e O₂ são consumo químico acumulado. ATP presente é o saldo intracelular. ATP bruto inclui interconversões de adenilatos. As casas decimais representam precisão de saída da simulação.

| Meio | Glicose | O₂ | ATP bruto | ATP presente | Lactato formado | pH interno |
|---|---:|---:|---:|---:|---:|---:|
| Aeróbio | 171,34 | 64,99 | 405,21 | 96,37 | 115,64 | 7,049 |
| Sem O₂ | 177,16 | 0 | 413,49 | 111,98 | 297,34 | 6,249 |
| Síntese | 195,61¹ | 68,68 | 418,16 | 56,43 | 86,25 | 7,052 |
| Sem glicose | 0 | 0 | 73,06 | 8,18 | 0 | 7,050 |
| Natural | 0 | 0 | 0 | 0 | 0 | 7,189 |

¹ Valores de síntese incluem dois ramos que competem pela glicose.

No primeiro minuto aeróbio, a sintase ainda estava bloqueada. Os 405,21 amol brutos vieram de 342,68 amol pela glicólise e 62,53 pela adenilato quinase. A rede consumiu 191,08 amol e a bomba de sódio 117,76. Mais tarde o gradiente sustentou produção adicional, chegando a 696,65 amol cumulativos pela sintase antes da ruptura. Sem O₂, a cadeia e a sintase ficaram em zero. A oxidação líquida de piruvato pode prosseguir enquanto houver NAD⁺, inclusive sem O₂. A reação agregada transfere elétrons para cofatores e não fornece ATP diretamente.

### Acompanhamento prolongado

| Meio | 1 h | 24 h | 7 dias | Diagnóstico |
|---|---|---|---|---|
| Aeróbio | Rompida | Rompida | Rompida | Tensão no segundo 470. Havia glicose e O₂ remanescentes. |
| Sem O₂ | Rompida | Rompida | Rompida | Tensão no segundo 114. Acumulou 429,14 amol de lactato. |
| Síntese | Rompida | Rompida | Rompida | Tensão no segundo 627. Incorporou 127,80 amol de DPPC. |
| Sem glicose | 0,00173 amol ATP | 2,21 × 10⁻⁶ amol ATP | 1,50 × 10⁻¹⁷ amol ATP | Intacta. Quase todos os adenilatos acabaram como AMP. |
| Natural | 0 ATP | 0 ATP | 0 ATP | Intacta. Sem glicose, adenilatos ou NAD⁺. |

Na escassez o ADP financiou transitoriamente a reação 2 ADP → ATP + AMP. As últimas frações são resíduos de um modelo contínuo e podem representar menos que uma molécula. Não se interpreta essa cauda como produção sustentável. No controle natural entraram 165,99 amol de O₂ na célula em sete dias. A disponibilidade de O₂ sozinha não ativou o metabolismo. Essa coleta não representa todo o planeta.

### Conservação e verificações independentes

A [suíte metabólica](../../tests/metabolism_tests.cpp) possui 15 testes. O total final foi **192/192 em C++ e 20/20 roteiros de regressão Godot**, incluindo 177 e 19 da etapa anterior, respectivamente. Os 19 roteiros sem janela emitiram uma mensagem de acesso ao repositório de certificados do Windows. Os testes são locais e terminaram com PASS. O teste de litoral rodou com renderização em 4096². O [roteiro do laboratório](../../tests/metabolism_smoke.gd) também rodou com OpenGL e gerou as quatro capturas. Exercitou controles, histórico, comparação, pausa, avanços, gravação e leitura pelo menu e três dimensões de janela.

| Verificação | Evidência |
|---|---|
| Rede, matéria e energia | Cada reação equilibra átomos e carga. A soma da oxidação, oxidase e síntese recompõe os coeficientes, ΔH e ΔG°′ da regra de referência. Os rendimentos fixos ficam fora da rede. |
| Glicólise, ATP e bomba | Com a conversão de dois ADP desativada e sem ATP inicial, houve consumo de glicose, bombeamento de Na⁺, produção pela sintase e reciclagem de NAD. NAD total, adenilatos e saldo ATP foram conferidos a 10⁻²⁸ mol. |
| Gradiente e fuga | Só ADP e Pi não bastaram. Com 6 amol de H⁺ adicionados explicitamente ao meio experimental, a sintase respeitou 4 H⁺ por ATP e a carga separada. A fuga reduziu o potencial sem acrescentar ATP. |
| Bloqueios | Foram retirados separadamente glicose, Pi, NAD⁺ e ADP. O indicador distinguiu o reagente em falta do catalisador desativado. |
| Esgotamento e recuperação | Após 1 h sem glicose, havia menos de 0,01 amol de ATP. Foram somados 600 amol de glicose ao banho. Em 50 s aumentaram ATP, glicólise e reciclagem de AMP. |
| Síntese | Verificadas as extensões de G6P, alanina, aspartato, glicilglicina, UMP, DPPC e inserção. DPPC livre mais incorporado reproduziu a extensão de síntese a 10⁻²⁸ mol. |
| Ordem e competição | Inverter a configuração da ATPase e da ligase produziu o mesmo inventário e fluxos. Ambas consumiram parte do ATP limitado. Duas células disputando 100 amol de glicose tiveram razão de consumos de 0,999996 em 60 s. Restaram 63,26% no banho. A prioridade rotativa conserva o estoque, com pequena assimetria. |
| Ambiente | Em cópias controladas da hidrologia, glicose existente alimentou uma célula equipada e lactato retornou à superfície e aos poros. O teste somou bacia, amostra e célula e conferiu o retorno de contraíons. A aeração foi verificada contra a coluna de ar. |
| Persistência | Leitura do [arquivo original 0.15.2](../../tests/fixtures/universe-0.15.2.bin), sem ativar metabolismo antigo. Após novo salvamento, 1.200 ticks adicionais de Turbo em duas instâncias coincidiram para inventários, fluxos, carga, histórico, balanços, água e vínculos. |
| Referência fixa | 512 células com repouso, perturbação térmica e adição de substrato. Execução adaptativa com quatro threads e fixa com uma thread produziram estados idênticos após 48 passos. Newton com carbonato e fosfato foi comparado à bisseção a 10⁻¹⁰ unidade de pH. |

Nas 45 observações, o balanço confere o estoque mais exportações contra entradas e estequiometria acumulada, incluindo a membrana. O limite por espécie é 10⁻³⁰ mol mais 10⁻⁸ vezes o total movimentado e presente. Essa escala inclui as extensões brutas porque o ATP pode acabar quase zerado. Para energia, 10⁻²² J mais 10⁻⁸ da soma dos módulos de entradas, entalpia líquida de reação e armazenamento. O controle elétrico adicional confronta a carga do citoplasma com a do capacitor. O trabalho dissipado não é contado como uma segunda fonte.

Máximos absolutos registrados, sem arredondar os estoques antes do cálculo.

| Amostras | Massa (kg) | Elementos (mol) | Carga (C) | Energia (J) | Espécies (mol) |
|---|---:|---:|---:|---:|---:|
| Bancada | 7,58e−25 | 8,41e−23 | 1,79e−22 | 4,28e−20 | 4,21e−23 |
| Incluindo 100 µL naturais | 5,75e−17 | 6,38e−15 | 1,79e−22 | 3,60e−12 | 3,19e−15 |

O erro absoluto maior nos 100 µL é dominado pelo estoque de água, gigantesco em relação ao volume celular. Por isso também foram testadas espécies individuais em cópias controladas do reservatório. O arquivo de ensaios usa amol nos estoques, extensões e totais de ATP, segundos nos tempos, mV no potencial e SI nos resíduos. Estado 2 indica ruptura. pH −1 significa indisponível.

## Custo e escalabilidade

Windows x64, Release, temporização de Lab::update sem renderização. Cada processo começa com um lote novo. São 240 passos até mil células, 64 para dez mil e 24 para cem mil. Isso equivale a 60, 16 e 6 s simulados. Lotes rápidos se repetem até 0,16 s de atualização acumulada ou 256 repetições. A contagem inclui o primeiro despacho dos trabalhadores. Criação, comandos, gravação de histórico gráfico e auditoria ficam fora do cronômetro. Cada população independente usa um meio por célula. O banho compartilhado tem 6 pL por célula e a mesma concentração inicial. O cenário perturbado passa de 298,15 para 310 K na metade. Escassez corresponde ao ensaio sem glicose. Equilíbrio usa soluções isotônicas e rede habilitada sem substratos.

Tempo médio em ms por passo de 0,25 s, com até quatro threads. Menos de 512 células ou um único meio usam uma thread.

| Células | Equilíbrio | Ativas | Escassez | Perturbação | Meio único ativo |
|---:|---:|---:|---:|---:|---:|
| 1 | 0,000085 | 0,0112 | 0,0056 | 0,0118 | 0,0113 |
| 100 | 0,0077 | 1,116 | 0,577 | 1,172 | 1,109 |
| 1.000 | 0,080 | 4,329 | 2,405 | 4,420 | 9,608 |
| 10.000 | 0,483 | 41,437 | 21,143 | 43,847 | 93,441 |
| 100.000 | 8,785 | 426,778 | 202,855 | 505,936 | 1.067,523 |

Ativas em meios independentes. O consumo de glicose continuou positivo em todas as células ao final. A janela de seis segundos mede a ativação inicial, sem abranger a fase tardia de síntese por gradiente. Em 100 mil células a média acumulada já alcançou 15,35 amol de glicose consumida e 38,18 amol de ATP bruto por célula.

| Células | 1 thread, ms | 2 threads, ms | Até 4, ms/s simulado | Velocidade | Δ memória residente, MiB | CPU equivalente |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 0,0112 | — | 0,0447 | 22.381× | 0,15 | 1,07 |
| 100 | 1,116 | — | 4,46 | 224,00× | 0,48 | 1,05 |
| 1.000 | 9,309 | 5,376 | 17,31 | 57,76× | 3,66 | 3,22 |
| 10.000 | 91,62 | 51,07 | 165,75 | 6,03× | 30,86 | 3,24 |
| 100.000 | 926,60 | 589,95 | 1.707,11 | 0,586× | 278,97 | 3,75 |

CPU equivalente = tempo de usuário mais kernel dividido pelo tempo de parede. O contador do Windows é grosseiro para lotes muito curtos. Em especial, o valor bruto de CPU no equilíbrio unitário fica abaixo da resolução útil. Memória é a diferença observada no conjunto residente do processo após atualização, sem atribuição precisa por objeto. Os maiores cenários têm apenas um lote e são sensíveis à carga da máquina. Os dados são medições locais.

### Gargalos e comparação

- Na [carga original da 0.15.2](../../benchmarks/cells.cpp), transporte ativo e passivo sem metabolismo em grupos de 32, o controle de 100 mil caiu de 146,91 para 141,84 ms por passo. Não se infere ganho estatístico. A carga metabólica completa em meios independentes custa 426,78 ms e mantém estoques maiores. No meio compartilhado, a resolução sequencial custa 1.067,52 ms e atinge 0,234×.
- A 10 mil, retirar as reações deixou 8,92 ms de transporte. Manter a rede sem cadeia, sintase e fuga custou 24,68 ms. A rede completa chegou a 41,44 ms. Desligar o canal e a bomba de Na⁺ na rede completa deu 39,14 ms. São comparações por remoção de componentes com trajetórias diferentes. Não são custos aditivos nem um perfil de cada função.
- O cache local evita repetir logaritmos por espécie na mesma avaliação. A derivada do carbonato no Newton com retorno à bisseção e o atalho da fuga sem H⁺ reduziram duas observações de 59,92 e 64,96 ms para 42,33 e 42,26 ms. A rede ativa em passo fixo marcou 40,97 ms. A adaptação só evita atualizar meios sem alterações, mantendo verificação em até 16 passos e reativação por eventos. Não força repouso de redes com fluxo.
- No controle de universo 256² sem células, sete execuções de 432 mil ticks em Turbo deram mediana de 0,1482 s frente a 0,1597 s na série histórica. Água e energia impressas foram as mesmas. Não se observou regressão nesta carga. O teste não abrange todos os tamanhos de mundo.
- Para repetir, ative a ferramenta local com `.tools\ambiente.cmd` no cmd, compile os alvos `xy_tests xy_metabench xy_cellbench xy_bio_idle` no preset `core-release` e rode `ctest --preset core-release --output-on-failure`. Use `build\core-release\xy_metabench.exe 604800` para os ensaios e `pwsh -NoProfile -File benchmarks\metabolism.ps1` para a matriz. O roteiro escreve em build. O preset `release` produz a extensão usada pelo Godot.

## Parecer para a Etapa 15.4

A base está apta a ensaios de homeostase em pequena escala. A primeira prioridade é explicar e reduzir o excesso de tensão por balanços osmóticos, acidez e custo de manutenção. Medir separadamente dano, permeabilidade e incorporação de membrana antes de ajustar limiares. Também é preciso rever a rigidez dos canais e a dependência do passo, sobretudo com o canal de sódio fechado. Um teste de acoplamento atingiu −484 mV, extremo para interpretação fisiológica.

A próxima comparação deve variar a discretização e a ordem dos lotes em meios compartilhados, preservar a soma de estoques e medir os custos de atualização do histórico em massa. O passo fixo usado aqui verifica a otimização adaptativa no mesmo dt. Não prova convergência com dt menor. A etapa atual não demonstra sobrevivência sustentada, divisão nem origem da vida.
