# Termodinâmica experimental do Projeto XY

## Arquitetura e relógio

A simulação C++ mantém uma rede térmica para o laboratório e uma rede independente por chunk ativado. O scheduler executa a mecânica a cada tick e o módulo térmico a cada 60 ticks na configuração de produção, equivalente a 1 s simulado. A frequência térmica pode ser configurada internamente em ticks. As alterações interativas entram em fronteiras de tick. Uma potência configurada passa a valer no próximo passo térmico, que usa um intervalo inteiro. A interface lê o estado do mesmo motor e envia comandos por meio da GDExtension.

O reservatório armazena o identificador estável do material, a massa em kg e uma única variável energética em J. Temperatura, capacidade e frações de fase são derivadas. A temperatura inicial guardada para inspeção é um dado histórico. O passo usa vetores contíguos com buffers auxiliares reaproveitados. Os gráficos mantêm até 120 amostras da interface com eixo de tempo simulado.

## Grandezas, unidades e catálogo

Temperatura indica o estado térmico e é expressa internamente em K. O calor é energia em trânsito motivada por uma diferença de temperatura. A energia interna descreve o estado de um sistema. Para sólidos secos idealizados, armazenamos sua variação térmica sensível. Para mudanças de fase da água, armazenamos a entalpia relativa a pressão fixa. Em geral, `H = U + pV`. O modelo guarda uma coluna de energia por reservatório e contabiliza a entalpia da água e a energia sensível dos sólidos uma vez cada. [OpenStax, capacidade térmica e calorimetria](https://openstax.org/books/university-physics-volume-2/pages/1-4-heat-transfer-specific-heat-and-calorimetry) · [NIST, propriedades termofísicas](https://webbook.nist.gov/chemistry/fluid/)

`T(K) = t(°C) + 273,15`. Em um ramo de fase pura, a capacidade é `C = m·c` em J/K, o calor sensível é `Q = C·ΔT` em J e a variação de temperatura é `ΔT = Q/C`. A potência é dada em W e a densidade superficial do fluxo em W/m². Entradas com temperatura absoluta negativa ou valores não finitos são recusadas. O núcleo experimental aceita 0 a 2.000 K para limitar o domínio numérico. Os valores constantes usados no modelo são aproximações adequadas sobretudo perto da referência e nos intervalos demonstrados. Em um patamar de fase, a leitura mostra que a derivada sensível deixa de ser a grandeza apropriada.

| Material | Estado de referência | Densidade de referência (kg/m³) | c (J/(kg·K)) | k (W/(m·K)) |
|---|---|---:|---:|---:|
| Rocha genérica | Sólido | 2.605,5 | 800 | 2,50 |
| Granito | Sólido | 2.637,96 | 840 | 3,00 |
| Basalto | Sólido | 2.895,75 | 840 | 1,90 |
| Calcário | Sólido | 2.493,2 | 710 | 2,50 |
| Arenito | Sólido | 2.226 | 795 | 2,30 |
| Argila | Sólido | 1.414,4 | 850 | 0,35 |
| Cascalho | Sólido | 1.755,6 | 800 | 0,45 |
| Areia | Sólido | 1.590 | 830 | 0,30 |
| Sedimentos | Sólido | 1.420,4 | 800 | 0,38 |
| Solo mineral | Sólido | 1.378 | 800 | 0,40 |
| Água | Líquido | 998,2 | 4.180 | 0,598 |

A referência nominal é **293,15 K**. Os sólidos usam densidade aparente seca já existente. A condutividade dos materiais granulares é aparente e representa uma amostra seca com seus poros. Os números das rochas e dos grãos são valores representativos aproximados adotados pelo simulador, sujeitos a variação com composição, umidade e textura. O catálogo mantém o indicador de disponibilidade de cada propriedade. Solos, sedimentos e rochas são sólidos de referência com calor específico constante. [USGS, Thermal Properties of Rocks](https://pubs.usgs.gov/publication/ofr88441) · [OpenStax, valores de calor específico](https://openstax.org/books/university-physics-volume-2/pages/1-4-heat-transfer-specific-heat-and-calorimetry)

## Água e entalpia

O modelo adota **101.325 Pa**, fusão a **273,15 K** e ebulição a **373,15 K**. Gelo, líquido e vapor compartilham o ID `Material::water`. O zero de entalpia específica `h = H/m` é gelo no ponto de fusão. O zero de energia sensível dos sólidos também é 273,15 K. Leituras negativas abaixo da referência são válidas.

| Intervalo de entalpia específica | Estado ou mistura | Regra |
|---|---|---|
| h < 0 | Gelo | T = 273,15 + h / 2.100 |
| 0 a 333.500 J/kg | Gelo e líquido | T = 273,15 K, fração líquida = h / 333.500 |
| 333.500 a 751.500 J/kg | Líquido | T = 273,15 + (h − 333.500) / 4.180 |
| 751.500 a 3.008.500 J/kg | Líquido e vapor | T = 373,15 K, fração gasosa = (h − 751.500) / 2.257.000 |
| h > 3.008.500 J/kg | Vapor | T = 373,15 + (h − 3.008.500) / 2.000 |

A soma das frações é 1. O calor latente é `Q = m_transformada·L`. Os coeficientes são arredondados para o experimento e os processos inversos percorrem a mesma curva. No ponto de transição exato, a fase inicial pode ser indicada pelo usuário. As condutividades de referência de gelo, líquido e vapor adotadas são 2,2, 0,598 e 0,025 W/(m·K). Em misturas, a rede usa resistência em série ponderada pelas frações mássicas, uma aproximação geométrica de contato. Pressão constante é condição imposta. Volume, expansão, trabalho `pΔV` explícito e curvas de pressão ficam para modelos posteriores. [OpenStax, mudanças de fase](https://openstax.org/books/university-physics-volume-2/pages/1-5-phase-changes) · [IAPWS, propriedades de água, vapor e gelo](https://iapws.org/technical-guidance/release) · [NIST, estado de referência, entalpia e energia interna](https://webbook.nist.gov/chemistry/fluid/)

## Condução e limites de estabilidade

Uma fronteira entre dois volumes concentrados tem área A em m² e distâncias efetivas L₁ e L₂ do centro de cada reservatório até a interface. Para dois materiais, a resistência equivalente é `R = (L₁/k₁ + L₂/k₂)/A` e a condutância é `G = 1/R`. No limite de um passo curto, a lei de Fourier dá `Q = G·(T₁ − T₂)·Δt`. O mesmo Q é subtraído de um lado e adicionado ao outro. [OpenStax, condução e paredes compostas](https://openstax.org/books/university-physics-volume-2/pages/1-6-mechanisms-of-heat-transfer)

Cada subpasso deriva temperaturas e condutividades de uma fotografia do estado. Para cada nó, `rᵢ = ΣGᵢⱼ / Cminᵢ`. A capacidade mínima da água é `m·2.000`, um limite inferior dos ramos sensíveis. O passo térmico é subdividido em `clamp(ceil(2·Δt·max(rᵢ)), 1, 16)` subpassos iguais. Em cada aresta, `s = Δt_sub·(rᵢ+rⱼ)` e o incremento de Fourier é multiplicado por `(1−exp(−s))/s`, com limite 1 quando s tende a zero. O cálculo usa `expm1` ou a expansão local para evitar cancelamento. Cada contato recebe, no máximo, a fração `Gᵢⱼ/ΣGᵢ` da capacidade mínima de troca de seu nó. A soma dessas frações é 1. A atualização térmica isolada permanece entre os extremos da fotografia, inclusive quando o limite de 16 subpassos é alcançado. A ordem dos contatos é canônica e os deltas são aplicados em lote.

Para um único par com propriedades fixas e capacidades usadas diretamente no cálculo de r, a expressão coincide com a solução exponencial. Com vários contatos ou fases variáveis, é uma aproximação conservativa. Passos grandes podem alterar a velocidade do transiente. A energia de uma fonte de potência é aplicada no início do intervalo térmico e os contatos em seguida. O resfriamento contínuo para no limite do domínio; o balanço registra apenas a energia efetivamente solicitada dentro da faixa. A temperatura de equilíbrio mostrada usa a média ponderada por capacidade quando os estados puros comportam o resultado.

## Regiões térmicas

O padrão permanece em 4.096 × 4.096 células e chunks de 32 × 32. Até 16 chunks podem ser ativados explicitamente. Cada célula ativa usa até 0,50 m do topo da cobertura e até 0,50 m do topo do substrato. A massa térmica é `área da célula · profundidade efetiva · densidade aparente seca`. A resistência vertical inclui o trecho de cobertura entre os volumes modelados. A condução horizontal usa vizinhos cardinais, área igual ao comprimento de célula vezes a menor profundidade de contato e meia célula de distância de cada lado. As bordas dos chunks ativos são isoladas, inclusive entre chunks adjacentes. Na ativação, a temperatura inicial das camadas vem da interpolação bilinear entre os centros das amostras ambientais da geração. A meia célula amostral externa usa o valor da borda. A inspeção apresenta a estimativa procedural original, a temperatura física inicial interpolada e a leitura atual em separado.

Fora das regiões ativas, a temperatura continua identificada como estimativa ambiental. A inicialização herda altitude, latitude e variação regional do campo anterior. A distância da água permanece um diagnóstico ambiental. Os mapas de temperatura física e capacidade mostram apenas os chunks ativos e são gerados sob demanda. O calor específico e a condutividade dos mapas estáticos vêm do material superficial de referência. A simulação do chunk continua fora da tela. As camadas profundas, as águas hidrográficas e a atmosfera ficam fora dessa rede experimental.

## Balanços e próximos contratos

As fronteiras de cada experimento admitem três configurações. Aberta troca matéria e energia com o exterior. Fechada troca apenas energia. Isolada permite redistribuição entre reservatórios da própria rede. O contato A/B pode ser desconectado separadamente da fronteira do experimento. Uma transferência de massa interna move matéria de ID compatível e a energia específica média do doador. Os dois novos estados são validados antes de confirmar a alteração. O modelo recoloca o conteúdo resultante em equilíbrio local. A matéria introduzida pelo laboratório é externa. O balanço usa `final = inicial + entrada − saída`; a quantidade transferida internamente é um diagnóstico distinto. A massa transformada registra a redistribuição entre as fases de um reservatório. A fase gasosa permanece contabilizada.

Os balanços térmicos registram estado inicial, final, trocas internas, entradas, saídas e resíduo. As entradas e saídas transportadas por matéria referem-se à mesma base do reservatório e podem ser valores energéticos com sinal. Agregação em `long double` reduz o erro de soma. O resíduo relativo divide o erro absoluto pelo maior valor entre 1 e a soma dos módulos do estado inicial e das entradas e saídas. Os diagnósticos de mecânica mostram cinética, potencial, energia de corpos introduzidos/removidos, trabalho, dissipação pendente e resíduo numérico. A dissipação e o resíduo mecânicos permanecem em contas próprias.

Uma futura versão de salvamento deve registrar a versão de `ThermalState`, o modelo de água, o relógio e o período térmico, a configuração de cada rede, energia, massa, identificadores, fronteiras, geometria dos contatos, potência, balanços e identidade das regiões. Temperatura e frações serão recalculadas após a leitura. Expansão e trabalho de volume, convecção, radiação, transporte de gases, evaporação superficial, sublimação, umidade do solo e acoplamento térmico dinâmico à hidrologia continuam como pontos de integração posteriores.
