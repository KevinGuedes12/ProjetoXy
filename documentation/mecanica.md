# Tempo universal e mecânica clássica

## Relógio e execução

`Simulation` é a proprietária do relógio, do scheduler e dos corpos. O núcleo roda diretamente por chamadas C++ nos testes e nos programas sem interface. O adaptador `RealtimeSimulation` usa `std::chrono::steady_clock` e uma thread com espera de 2 ms entre atualizações. A GDExtension solicita comandos por meio de um mutex e lê cópias do estado em fronteiras de tick. O Godot desenha esses resultados. Câmera, zoom, renderizador e FPS podem variar durante um experimento.

O relógio começa parado e usa 60 ticks por segundo simulado. O passo físico é sempre `1/60 s` na configuração padrão, e o tempo simulado é `ticks / frequência`. O contador usa 64 bits. Desde a 0.14.1, a barra oferece 1×, 2×, 4×, 10×, 50× e 100×. A opção antiga de 5× continua disponível no laboratório. Frações inteiras, em unidades de um bilionésimo de tick, evitam erros de soma ao distribuir o mesmo tempo de parede em intervalos diferentes. O limite padrão no núcleo é de 16 ticks por chamada. Novos universos interativos usam lotes de até 64 ticks e controle de admissão antes de agendar trabalho. As revisões carregadas mantêm o tamanho de lote salvo. [Detalhes da 0.14.1](etapa14-1.md) O excedente fica na fila e aparece como sobrecarga enquanto a simulação está em execução. A interface também apresenta a taxa medida em janelas de pelo menos 0,5 s, que pode ficar abaixo da solicitada. Frequência e limite são opções internas. O relógio aceita 1 a 240 Hz, e a configuração validada para uso é 60 Hz.

Pausar congela a fila, o contador, o resto fracionário e os corpos. O tempo real segue disponível. Um passo manual executa exatamente um tick enquanto a simulação está parada ou pausada e preserva a fila. O ensaio também pode pedir que o relógio pare em um tick-alvo exato. Comandos de criação, remoção e força são ordenados em fronteiras de tick. A força introduzida é acumulada para o próximo tick executado. A execução interativa pode colocar comandos em ticks diferentes conforme o momento em que o usuário os envia.

O tempo de processamento por tick é o tempo monotônico decorrido no scheduler e nos sistemas de um lote, dividido pelos ticks processados. A interface tem medidores separados para renderização CPU/GPU do viewport. Um travessão indica indisponibilidade da métrica gráfica. O uso de CPU do processo é obtido no Windows pelo script de medição. [Medição de renderização por viewport no Godot](https://docs.godotengine.org/en/stable/classes/class_renderingserver.html)

## Scheduler e contratos

`Scheduler` valida identificadores, períodos em ticks, prioridades e dependências ao construir o plano. Uma dependência deve despertar em todos os ticks de seu dependente, então o período deste deve ser múltiplo do período da dependência. Ciclos e referências inválidas abortam a configuração. Entre os módulos aptos, um número menor de prioridade executa primeiro. Empates usam a ordem de registro. Cada módulo recebe o tick absoluto e o intervalo acumulado de seu próprio período. A mecânica é o único módulo registrado e executa a cada tick.

O relógio expõe `ClockState` versionado com contador, modo, velocidade, fila e resto. Uma restauração futura deve usar também a frequência e o limite da configuração, e gravar os estados dos sistemas na mesma fronteira de tick. Os corpos e as constantes têm versões explícitas. Um formato persistente deve codificar os campos e as unidades individualmente, junto com as versões e a identidade do terreno. Deve incluir forças pendentes, a sequência de identificadores e comandos programados se precisar retomar ou repetir uma trajetória. O armazenamento completo fica para outra etapa.

Dados compartilhados do terreno são imutáveis após a geração. Ao publicar outro mundo, a integração encerra a execução do anterior antes de liberar o terreno. Cada mundo recebe sua própria simulação. IDs de corpos são crescentes e estáveis durante a vida desse mundo. Os corpos ficam em um vetor contíguo. Corpos inativos têm seus cálculos suspensos e a trajetória de um corpo independe da sua presença na tela. Agrupar corpos ativos por chunk com iteração estável é uma evolução possível para melhorar localidade sem alterar o contrato temporal.

## Espaço e terreno

X e Y são distâncias horizontais em metros desde a borda superior esquerda da grade original. Z é altitude e cresce para cima. A cena permanece top-down e usa X/Y divididos por metros por célula. O solo físico interpola bilinearmente as alturas dos quatro centros de célula vizinhos. O gradiente é a derivada dessa interpolação, a inclinação é `atan(hypot(dz/dx, dz/dy))`, e a normal ascendente é a direção normalizada de `(-dz/dx, -dz/dy, 1)`. A mesma consulta funciona dos dois lados de um limite de chunk. A meia célula externa usa a amostra da borda e gradiente zero no eixo limitado.

Material e presença de água vêm da célula que contém a posição. A consulta aceita `[0, largura) × [0, altura)`. O contato de um corpo usa a altitude sólida interpolada, inclusive quando a célula contém água. As quatro paredes fechadas limitam as posições e removem a componente de velocidade que ultrapassou a fronteira. A geologia e as alturas geradas continuam consultáveis em suas representações originais. A interpolação descreve uma aproximação geométrica da superfície.

## Grandezas e integração

| Grandeza | Modelo e unidade |
|---|---|
| Gravidade local | `g = (0, 0, −9,81) m/s²` |
| Altitude de referência | `z₀ = 0 m` |
| Peso | `P = m·9,81`, em N |
| Força e aceleração | `F = m·a`, em N. A aceleração correspondente é `a = F/m`. |
| Energia cinética | `Ec = ½m·(v·v)`, em J |
| Energia potencial | `Ep = m·9,81·(z − z₀)`, em J. A diferença entre altitudes usa `m·9,81·(z₂ − z₁)`. |
| Energia mecânica | `Em = Ec + Ep`, em J |
| Momento linear | `p = m·v`, em kg·m/s |
| Volume aparente | `V = m/ρaparente,seca`, em m³. A densidade usada vem do catálogo para o sólido experimental. |

`PhysicalConstants` centraliza o campo uniforme e a altitude de referência. As energias abaixo da referência podem ser negativas. A força externa pode ser acumulada em um corpo ou aplicada atomicamente como um par `+F` e `−F` em dois corpos ativos. A cada tick, Euler semi-implícito atualiza primeiro `v' = v + a·Δt` e depois `x' = x + v'·Δt`. A resolução de contato projeta posição e velocidade conforme necessário. A aceleração e a força resultante da inspeção são equivalentes a `Δv/Δt` e `m·Δv/Δt`, incluindo os impulsos do tick. O acumulador de forças temporárias é então limpo.

Massas, volume derivado, vetores e resultados são validados antes de publicar um estado. A massa deve ser positiva, o sólido tem de existir no catálogo e a restituição pertence ao intervalo de 0 a 1. Se a atualização de um corpo exceder a representação numérica, ele fica inativo preservando o último estado finito. O núcleo usa `double`. A camada visual utiliza os vetores padrão do Godot para desenhar e apresenta as coordenadas escalares medidas pelo núcleo em `double`. O determinismo medido cobre a mesma compilação, configuração, estado inicial, tick de comando e número de ticks. Outra arquitetura ou compilador pode produzir diferenças de ponto flutuante.

## Contato, atrito e energia

Cada corpo experimental é um ponto com massa. O volume é uma leitura de matéria. A superfície é uma fronteira estática que oferece suporte e impulso de contato. Após a previsão, um ponto abaixo do solo é elevado à altitude local. A velocidade normal de entrada é substituída pela velocidade normal de saída dada pela restituição. Impactos abaixo de 0,25 m/s usam saída normal zero para estabilizar o repouso. Um limite de energia no impacto considera a energia anterior, a diferença gravitacional e o trabalho externo estimado para a posição corrigida.

Em suporte, o impulso normal remove a tendência de movimento para dentro. O atrito estático pode cancelar o impulso tangencial até `μs·Jn`. Em deslizamento e em impactos, a redução cinética fica limitada a `μk·Jn` e à magnitude tangencial presente. Assim a gravidade tangencial pode mover um corpo em encostas íngremes e o atrito nunca inverte a velocidade por excesso de correção. Os pares experimentais usam valores de referência adimensionais `μs/μk` de 0,60/0,45 para dois consolidados, 0,50/0,35 quando pelo menos um é areia ou cascalho e 0,42/0,30 nos demais pares. São parâmetros do ensaio. [Modelo de Coulomb, OpenStax](https://openstax.org/books/university-physics-volume-1/pages/6-2-friction)

O trabalho experimental aproximado soma `Fexterna·Δx`. As perdas diagnósticas somam as reduções de energia cinética atribuídas a impulsos dissipativos e atrito. O erro do integrador e as correções geométricas também afetam a energia mecânica. O diagnóstico cobre energia mecânica. Reservatórios térmicos ficam para uma etapa posterior. O teste de queda livre mede a convergência de primeira ordem esperada. [Euler semi-implícito](https://gafferongames.com/post/integration_basics/) · [Passo de tempo fixo](https://gafferongames.com/post/fix_your_timestep/)

## Laboratório e limites

O laboratório comporta até 10.000 corpos experimentais. O registro em memória conserva as últimas 256 criações e remoções, com tick, ID, material e massa. Limpar corpos pausa o tempo e registra as remoções, mantendo o contador universal. A escolha do ponto e o indicador de altura permitem observar quedas verticais no mapa 2D. Vetores ciano e laranja mostram as componentes horizontais de velocidade e força.

O contato usa o ponto no fim do passo. Em velocidades altas, pode saltar feições estreitas entre amostras. O gradiente pode mudar abruptamente na fronteira de trechos bilineares. São hipóteses compatíveis com o diagnóstico atual de encostas, fronteiras e impactos simples. Colisões entre corpos, rotação, contato volumétrico, fluidos, empuxo, arrasto, erosão, calor, química, sistemas biológicos e salvamento ficam para suas etapas.

**Pendências de hidrologia.** Revisitar as rotas cardinais D4 e a representação de rotas potenciais que permanecem secas, o preenchimento estático de depressões e lagos, a estimativa de profundidade dos canais e o balanço de volume/escoamento. As regras e os resultados da Etapa 03 seguem documentados na [geografia](geografia.md).
