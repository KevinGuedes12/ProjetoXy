# Hidrologia dinâmica · 0.11.0

> Este documento registra a etapa original. Consulte as [alterações da versão 0.14.1](etapa14-1.md) para os critérios e limites atuais.

## Como observar

Em **Laboratório → Água**, clique numa célula. O ponto escolhe a bacia e sua coluna atmosférica. A chuva é regional e a vazão indica os componentes para leste e sul. A profundidade local pode ser zero na parte alta de uma bacia com água acumulada no fundo. A curva acompanha até 90 leituras do líquido, gelo e solo daquela bacia, com escala comum em kg. Os nove mapas depois dos mapas de ar mostram profundidade média inundada, intensidade e direção do escoamento, evaporação, chuva, umidade volumétrica e saturação dos poros, fração de gelo e molalidade total. Os mapas regionais agregam os valores das bacias de cada coluna. As setas são a resultante dos fluxos nas passagens. Fluxos opostos podem se cancelar.

[Captura do laboratório e do mapa de direção no Godot](etapa11/agua.png)

Experimentos alteram o universo aberto. É possível salvar uma revisão antes de começar.

- Escolha um trecho inclinado, adicione água e sal, depois acelere para 10×. Compare o nível e o transporte nas bacias vizinhas com os de uma depressão. Água despejada no alto do mesmo compartimento se reúne no fundo durante o passo regional.
- Para estudar as fases, escolha uma bacia seca, adicione água a 20 °C e retire 250 kJ/kg. Parte da água congela. Devolver o calor inverte a transformação se as outras trocas forem desprezíveis. A aba também permite indicar o total em MJ.
- Para observar a sequência condensação e chuva, aumente o vapor até ultrapassar 100% de umidade relativa na aba Ar. Observe o estoque suspenso após o primeiro passo e a precipitação nos seguintes, se o limiar for superado. Uma atmosfera inicialmente insaturada pode permanecer sem chuva.
- Um tanque térmico aberto fornece água ou gelo por ID. Uma solução química com líquido fornece íons por ID e quantidade molar. As entradas diretas de água, calor, vapor e NaCl são intervenções de bancada. Para avaliar o ciclo fechado, interrompa as intervenções e acompanhe os resíduos.

## Um inventário de H₂O

A [geografia](../engine/world/generation/hydrology.cpp) continua com 4.096² amostras no mundo padrão. O volume inicial é a soma de área horizontal vezes profundidade. A densidade de referência de 998,2 kg/m³ vem do material água. Cada massa assim obtida entra uma única vez no vetor de bacias. Os mapas originais, as colunas geológicas e as estatísticas de geração preservam a condição inicial. O mapa natural permanece uma referência geográfica. Os nove diagnósticos novos acompanham os estoques atuais.

A massa natural é a soma de líquido e gelo superficiais, água nos poros, vapor do ar e gotas suspensas. A massa global exibida acrescenta os tanques de água da bancada térmica e os mols de H₂O dos recipientes químicos multiplicados pela massa molar comum. A bancada tem entradas, saídas e reações próprias. A transferência de um tanque debita o estoque e a entalpia de origem. Ela aparece como entrada no domínio natural. A química pode consumir ou formar H₂O, de modo que o teste de conservação de água em ciclo fechado separa esses recipientes. Os elementos químicos são contabilizados nas transferências de solutos.

## Relevo, armazenamento e passagens

A [construção do grafo](../engine/environment/drainage.cpp) percorre o terreno na geração e na leitura. A cada célula associa o vizinho cardinal mais baixo da mesma classe de água e da mesma região. Empates descem pelo índice. As células que alcançam o mesmo mínimo formam um compartimento. Trechos de rio são ainda cortados nos limites de blocos de quatro células para manter a queda ao longo do canal. Essa subdivisão não abre canais. Cada ligação exige uma face compartilhada. A soleira corresponde ao menor máximo das duas cotas das faces candidatas. O caminho até o mínimo de cada lado é monotônico. Uma crista acima do nível do doador bloqueia a passagem mesmo dentro de um chunk.

Se z é o nível, A a área de uma célula e zᵢ a cota do fundo, o volume é **V(z) = A Σ max(0, z − zᵢ)**. A busca usa cotas ordenadas e somas parciais a cada 16 células. A área molhada é a derivada por trechos de V. A massa dividida pela densidade fixa determina o nível. O gelo ocupa volume equivalente em água. Antes da primeira redistribuição, a leitura local conserva a profundidade do gerador. Ao equalizar os níveis dentro de um trecho, parte da forma do perfil fluvial original pode mudar, mantendo a massa.

O [passo hídrico](../engine/environment/water.cpp) calcula as vazões com os níveis anteriores ao transporte. Com desnível Δ = zᵤ − max(zᵥ, soleira) acima de 10⁻⁶ m, abertura h limitada pela profundidade líquida e largura L de uma face, a vazão volumétrica proposta é 0,35 L h √(2 g Δ / (1 + L/h)). O fator de resistência e o coeficiente são experimentais. Há um limite por par de um quarto do desnível vezes a menor área efetiva, com uma célula como área mínima de recepção. Todas as saídas do mesmo doador são reduzidas em conjunto para no máximo 45% do líquido. Um segundo vetor recebe os débitos e créditos de massa e entalpia. O mesmo volume retirado de uma bacia chega a outra. As bordas, inclusive saídas classificadas pelo gerador, são fechadas.

O modelo é quase estático. O balanço energético tratado é térmico, incluindo entalpia transportada e calor latente. A queda hidráulica orienta o transporte. Trabalho mecânico da corrente, dissipação da energia potencial em calor, ondas e circulação oceânica estão fora desse balanço. A largura de uma passagem representa uma face mesmo quando duas bacias compartilham uma margem extensa. A mistura interna é instantânea por passo. As vazões são aproximações sem calibração de campo.

## Fases e energia

A referência térmica é gelo a 273,15 K. Gelo abaixo desse ponto usa 2.100 J/(kg K). Entre 0 e 333.500 J/kg a temperatura permanece no patamar e a fração líquida cresce proporcionalmente à entalpia. Acima da fusão, hₗ = 333500 + 4180 t J/kg para t em °C. O vapor recebe hᵥ = 333500 + 2501000 + 1860 t. Assim **Lᵥ = 2501000 − 2320 t** J/kg. A 15 °C são 2,4662 MJ/kg. A relação de referência da [FAO, anexo 3](https://www.fao.org/4/X0490e/x0490e0k.htm) tem inclinação de −2.361 J/(kg °C). A pequena diferença decorre das capacidades adotadas. A fusão usa a pressão de referência da rede térmica. Salinidade e altitude ainda não deslocam as curvas de fase.

A superfície inicial da bacia usa a temperatura ambiental da célula de drenagem. Nas regiões térmicas ativas, a camada de até 0,5 m é uma amostra da água. A rede já calcula contato e radiação na amostra. Só a diferença de energia acumulada desde a projeção passa para a bacia. A amostra é reconstruída no fim do intervalo e a referência da rede ajustada. A leitura da bacia é discreta, com trocas de superfície pendentes até o próximo passo. Na migração a entalpia da camada existente substitui a estimativa da mesma massa.

Na área molhada sem amostra ativa, o módulo solar fornece irradiância no ponto médio, albedo e emissão térmica. O contato com ar usa 8 W/(m² K) com limite de capacidade. Para películas muito finas o incremento radiativo explícito é limitado a 20% da energia até o limite inferior ou até 350 K. O balanço usa a troca efetivamente aplicada. Se a rede ativa atingir o patamar da ebulição, o excedente de entalpia passa ao ar com a massa de vapor correspondente.

A [atmosfera](atmosfera.md) fornece pᵥ e a curva de saturação. A taxa potencial em kg/s é 1,5 × 10⁻⁸ A (1 + f) max(0, eₛ(Tágua) − pᵥ). O fator f varia de 0 a 2 conforme o fluxo resultante de ar relativo à massa da coluna em 120 s. A evaporação ambiental consome no máximo 25% do líquido por passo e no máximo a entalpia disponível acima da referência de gelo dividida por hᵥ. O débito hᵥ Δm na água é o crédito no ar. O resfriamento pode congelar parte da massa restante.

A supersaturação condensa a fração 1 − exp(−Δt/120 s) do excesso estimado de vapor, limitando o aquecimento latente a aproximadamente 1 K por passo. A gota armazena entalpia líquida entre 0 e 60 °C. A diferença fica no ar. O reservatório de condensado permanece na coluna onde se formou. Apenas o estoque anterior acima de 0,1 kg/m² precipita, com fração 1 − exp(−Δt/600 s). As bacias recebem massa e energia proporcionais às áreas horizontais. Os tempos e limiares são escolhas experimentais. O [USGS descreve o ciclo de condensação e precipitação](https://www.usgs.gov/water-science-school/science/precipitation-and-water-cycle). Não há microfísica de nuvens, neve ou transporte lateral de gotas.

## Poros e solutos

A capacidade dos poros soma ρ A φ d para cobertura e substrato com porosidade φ e espessura d. A condutividade usa K = k ρ g/μ, com permeabilidade intrínseca k da primeira camada presente e viscosidade de referência 0,001 Pa s. A infiltração assume gradiente unitário, corrige pela fração inundada e por 1 − saturação e respeita o espaço livre e metade do líquido por intervalo. A água infiltrada conserva sua entalpia e seus solutos. Está armazenada sem circulação profunda nem retorno capilar. A aproximação usa a [relação entre condutividade e permeabilidade do USGS](https://pubs.usgs.gov/twri/twri3-b2/pdf/twri_3-B2_b.pdf#page=5). As propriedades das camadas são as estimativas do catálogo.

Cada inventário de solutos existe apenas onde há espécies transferidas. A fração de mols transportada equivale à fração de líquido que sai. Evaporação e congelamento retêm solutos. Se faltar líquido, o estoque permanece. O painel indica zero nessa condição por convenção. A bancada adiciona NaCl como quantidades iguais de Na⁺ e Cl⁻. A ponte química verifica a fase aquosa do catálogo e retira os mols da origem. O painel expõe os quatro íons atualmente simulados. A arquitetura admite outras espécies aquosas do catálogo. Não se aplicam reações ambientais nem entalpia de dissolução na adição direta de sal já dissolvido.

## Relógio, arquivo e controle

O scheduler executa mecânica a 60 Hz, química a 4 Hz, radiação e térmica a cada segundo no padrão, ar a cada 5 s e água a cada 10 s, após o ar. Os passos têm tamanho fixo mesmo em 10×. O estado autoritativo é independente da câmera. O grafo é compartilhado com as capturas e os vetores transitórios de taxas e deltas são reutilizados. A atualização percorre compartimentos, passagens e as superfícies explicitamente ativas.

O [bloco 10](persistencia.md) guarda as massas, entalpias, fluxos, condensado, solo, solutos, contadores e tick da última atualização. Fases, concentrações e umidade são derivadas. A migração 0.9 cria o ar e a água, a 0.10 conserva o ar alterado. O primeiro passo cobre apenas o intervalo posterior ao tick carregado. A validação compara gases e água aos estoques iniciais, fluxos de fase e entradas. O saldo de energia de ar e água desconta entradas de bancada, radiação regional e a troca efetiva com as amostras, e inclui o débito atmosférico para a rede térmica. Cada rede térmica mantém sua verificação independente. A margem de leitura e gravação é relativa, de 10⁻⁸, com escala de referência para cancelamentos. Consulte [ensaios e limitações medidos](etapa11-medicoes.md).
