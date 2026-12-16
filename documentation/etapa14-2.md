# Projeto XY · 0.14.2

[Resultados, comparação e limitações](etapa14-2-medicoes.md) · [Versão anterior](etapa14-1.md)

## Relógio e Turbo

![Barra, calendário e mapa depois de um minuto simulado](etapa14-2/v142-60.png)

Todo universo entra em pausa. **Espaço** ou o triângulo inicia e pausa. O primeiro ícone, **Universo**, permite definir de 1 a 3.600 segundos simulados por segundo real. Escolha 1 para trabalhar em tempo real com o multiplicador 1×. A escala inicial é 60. A barra mostra data, hora local, pedido total, aceleração medida e estimativa para um dia completo no ritmo atual. A primeira estimativa leva pelo menos meio segundo. A pausa interrompe a medição.

| Botão | Pedido com base 60 | Duração ideal de um dia |
|---:|---:|---:|
| 1× | 60× | 24 min |
| 2× | 120× | 12 min |
| 4× | 240× | 6 min |
| 10× | 600× | 2 min 24 s |
| 50× | 3.000× | 28,8 s |
| 100× | 6.000× | 14,4 s |

A coluna final é teórica. O [relógio](../engine/simulation/clock.cpp) aplica a base uma vez na admissão em tempo real. Um segundo simulado continua tendo 60 ticks. O avanço explícito dos testes e do executável nativo recebe intervalos lógicos e mantém a escala anterior dessa API. O limite de admissão é de dez segundos simulados ou a distância até o alvo. A fila anterior e a fração de tick permanecem no relógio quando a máquina satura. O painel Desempenho informa o tempo real que excedeu a capacidade. A aceleração deriva dos ticks que terminaram.

A data usa a época solar do universo. O padrão começa ao meio-dia do primeiro dia do ano 1. A virada de mês ocorre à meia-noite. O calendário distribui os dias inteiros do ano astronômico de 365,2422 dias em meses civis, com o dia adicional em fevereiro. Para planetas com outros comprimentos de ano os doze meses recebem divisões proporcionais. O histórico climático continua usando períodos de 30 dias.

![Execução com mapa suspenso e data de parada](etapa14-2/turbo.png)

- **Turbo** suspende o mapa e a atualização dos painéis do terreno. O botão preserva a pausa. Pressione **Espaço** para executar sem alvo. O painel atualiza duas vezes por segundo. A CPU soma os núcleos lógicos do processo, portanto 200% equivale a dois núcleos ocupados. A memória é o conjunto residente do Godot.
- **Até a data** valida uma data futura no formato DD/MM/AAAA HH:MM:SS, inicia a execução e pausa no primeiro tick correspondente. **Sem alvo** retira a parada. **Voltar ao mapa** restaura a velocidade escolhida, mantendo o estado de execução ou pausa. Selecionar uma velocidade ou categoria do mapa também sai do Turbo.
- **Esc** continua abrindo o menu de salvamento. O salvamento automático segue as preferências do universo em segundos reais. O Turbo processa lotes seguidos, dando prioridade a comandos e salvamentos nas fronteiras físicas. Não há multiplicador artificial no Turbo.
- O arquivo de versão 1402 preserva escala, modo, instante de parada, fila, fração e agenda no bloco temporal. O carregamento das versões 700 a 1401 usa a base 60 e uma agenda vazia. Os índices de bacia permanecem os mesmos. Os inventários salvos são preservados. O novo modelo passa a atuar sobre eles na retomada. A transição não desfaz a água já transferida pela versão anterior. SQLite, compressão Zstandard e revisões continuam no mesmo repositório.

## Hidrologia

O gerador fornece a espessura de água dos rios a partir da vazão estimada. Antes, essa espessura ficava acima da altitude do terreno também nos contatos com as margens. A cada trecho o reservatório podia extravasar lateralmente desde o primeiro cálculo. A segunda limitação aparecia na convergência de fluxos. Cada passagem era limitada separadamente e a saída total era limitada por massa líquida. Uma coleção de passagens podia ultrapassar a capacidade do destino ou drenar além de uma soleira.

O [grafo](../engine/environment/drainage.cpp) usa a mesma geografia. A profundidade hidráulica do canal abaixo da superfície de referência é o volume inicial do trecho dividido pela sua área. É uma seção hidráulica equivalente. Não corta a geologia nem subtrai sedimento. O fundo e a superfície livre do rio recebem a mesma correção. A profundidade local resulta da diferença. O inspetor, a camada térmica e o mapa natural usam a curva volumétrica da bacia desde a abertura. Os mapas históricos continuam mostrando os dados gerados.

Para a cota z, o volume de um reservatório é a soma de área da célula vezes a parte positiva de z menos a cota do fundo. A inversão usa alturas ordenadas e somas parciais. Um intervalo de alturas pode ser reutilizado enquanto a massa continua estritamente acima da quebra inferior e até a superior. Mudanças de margem acionam nova busca. A topografia hidráulica inclui o deslocamento por deposição ou remoção de sedimentos. As passagens ligam faces ortogonais. Direções empatadas na mesma soleira recebem a média dos vetores.

O [transporte](../engine/environment/water.cpp) lê um estado comum após chuva, trocas térmicas e infiltração. Cada face propõe uma vazão no sentido da menor carga hidráulica, acima da maior entre a soleira e a superfície receptora. A tolerância de desnível é 1 µm. Os limites consideram o volume drenável acima da soleira e do ponto médio das duas superfícies, a capacidade receptora e até 45% da massa líquida do doador por etapa. As frações de capacidade competem entre todas as saídas e entradas. Um segundo percurso aplica as transferências simultâneas com entalpia, sais, íons e sedimentos.

As alturas e energias continuam sendo aproximações de reservatórios bem misturados. Não há solver de ondas ou velocidade tridimensional. A contabilidade energética mede os termos térmicos e radiativos do modelo. Não calcula a energia cinética de cada corrente nem o aquecimento viscoso pela perda de carga. A forma do canal, a largura efetiva de uma passagem e a cinética de infiltração ainda exigem calibração.

## Sistemas, atividade regional e eventos

| Sistema | Avanço |
|---|---|
| Mecânica | Até 60 Hz quando existem corpos |
| Sol e térmica | Sol a cada segundo nas regiões térmicas. Condução com 1 a 16 subpassos conforme rigidez, pelo menos dois em um contato com diferença superior a 30 K ou água em transição e gradiente térmico |
| Química | Recipientes com reações habilitadas, cadência lógica de 0,25 s e subpassos internos |
| Ar | Mistura a cada 5 s. Usa 2,5 s com pressão mais de 15% distante do equilíbrio da coluna ou temperatura fora de 225 a 340 K na simulação integrada |
| Água e solo | Janelas de 10 s. Dois subpassos quando o estoque em nuvem supera 6,1 kg/m² em qualquer coluna. Chuva e evaporação são agregadas para o clima |
| Clima e biomas | Clima a cada 10 s, classificação a cada 6 horas com a janela de confirmação existente |

O [agendador](../engine/simulation/simulation.cpp) salta até o menor prazo entre processos necessários, fim do lote e primeiro evento. Os sistemas ativos continuam recebendo o passo de referência. Sol, ar e estações permanecem independentes da câmera. A [agenda](../engine/simulation/events.hpp) ordena sinais por tick, prioridade crescente e identificador crescente. Há cancelamento e reagendamento sem trocar o identificador. Os sinais vencidos são entregues em lote antes da física daquele tick. Cada sinal acorda uma bacia. O tópico e o identificador do destinatário ficam disponíveis para integrações futuras. Os ouvintes são registrados pelo código do consumidor. O arquivo guarda apenas dados dos sinais.

O painel conta bacias, que são menores que os chunks em muitas áreas. O estado é reconstruído a partir dos estoques, das vazões e da chuva. Nenhum processo físico depende de uma textura ou da presença da câmera.

| Estado | Regra de trabalho |
|---|---|
| Adormecida | Sem água, chuva, sedimento suspenso ou solução em trânsito. Pula o equilíbrio vazio e as trocas sem massa. Conferência escalonada em até 36 janelas |
| Estável | Água sem fluxo relevante. Trocas verticais continuam. Conferência da cota sedimentar em até seis janelas |
| Ativa | Fluxo, filme raso, chuva ou intervenção. Conferência em até duas janelas |
| Crítica | Mudança de fase, transporte direcional acima de 20% do estoque por janela ou chuva intensa. Conferência em toda etapa |

A deposição, a erosão e intervenções invalidam a cota antes do prazo. As faces continuam verificando vizinhos a cada etapa hídrica. A classificação controla o trabalho omitido e a revisão das cotas. O subpasso de tempestade é comum ao domínio. Não há relógios independentes para fluxos em faces compartilhadas. Uma inundação limita o volume local e atualiza o estado, sem reduzir automaticamente toda a malha para passos de 5 s por causa de uma só frente.

O [grupo de trabalho](../engine/simulation/workers.hpp) usa a thread da simulação e até três auxiliares persistentes. Divide colunas, preparações de bacias e propostas de fluxo. Os custos e inventários são reduzidos em ordem fixa. Os vetores são reutilizados, com lista compacta para passagens com vazão. O acesso gráfico permanece no Godot.

## Reproduzir

No Prompt de Comando, na raiz preparada, execute os seguintes comandos. Os argumentos do núcleo são lado da grade, duração em segundos simulados e número de participantes. O quarto argumento opcional reference força a passagem tick a tick. Para sondar o fundo e as passagens iniciais de uma célula, informe também as coordenadas X e Y como no exemplo com batch. A seed nesta ferramenta de ensaio é 425729344589.

~~~bat
call .tools\ambiente.cmd
cmake --build --preset core-release
ctest --preset core-release
cmake --build --preset release --target xy_integration
build\core-release\xy_headless.exe 4096 600 4
build\core-release\xy_headless.exe 4096 600 1 reference
build\core-release\xy_headless.exe 4096 600 4 batch 2888 952
powershell -NoProfile -ExecutionPolicy Bypass -File tests\measure_environment_year.ps1 -Name audit142
powershell -NoProfile -ExecutionPolicy Bypass -File tests\measure_day.ps1 -Name novoDia
powershell -NoProfile -ExecutionPolicy Bypass -File tests\measure_game.ps1 -EnvironmentModel speed142
powershell -NoProfile -ExecutionPolicy Bypass -File tests\measure_game.ps1 -EnvironmentModel speed142
python tests\speed_metrics.py --142
if not exist build\margem142 mkdir build\margem142
"%GODOT_EXE%" --path "%CD%\game" --script "%CD%\tests\shore_smoke.gd" --max-fps 120 -- "%CD%\build\margem142" v142
~~~

O [executável nativo](../benchmarks/headless.cpp) gera um mundo isolado, verifica balanços e informa tempos. Não edita o catálogo de universos. O extrator substitui a tabela CSV da versão medida. Os [testes do Godot](../README.md) incluem controles, Turbo, salvamento e recuperação.
