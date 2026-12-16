# Matéria e estratos na Etapa 04

Projeto **0.4.0**, configuração do mundo **3**, gerador geográfico **2**, gerador de espessuras **1**. A grade de 4.096 × 4.096 células, a escala de 10 m por lado e os chunks de 32 × 32 mantêm os contratos geográficos da Etapa 03.

## Responsabilidades

| Módulo | Fonte dos dados e operações |
|---|---|
| `engine/materials` | Catálogo imutável, categorias, IDs estáveis e propriedades de referência. O antigo enum de geologia passou para este módulo. |
| `engine/physics` | Unidades SI, área, volume, massa e separação entre partículas e poros. |
| `engine/geology` | Geração determinística de espessuras, geometria das duas camadas e inventários agregados. |
| `engine/world` | Fonte da altitude e do vínculo com a hidrografia existente. Publica a espessura e as estatísticas juntamente com o mundo completo. |
| GDExtension e Godot | Consultam as propriedades e quantidades calculadas no núcleo. Desenham o esquema e os mapas diagnósticos sob demanda. |

O núcleo continua independente do Godot. A geologia horizontal e o material superficial continuam vindo do gerador geográfico. O catálogo apenas resolve o significado físico de seus IDs. A água mantém o estado hídrico da Etapa 03. O inventário por material e o resumo hídrico são duas visões do mesmo cálculo. A massa total soma a massa seca e a massa hídrica uma vez.

## Catálogo e valores adotados

Cada propriedade numérica tem estado **conhecida**, **aproximada**, **desconhecida** ou **não aplicável**. Os dois últimos estados carregam um valor ausente. A consulta da extensão também conserva essa distinção. Os estados físicos de referência são sólido e líquido.

| ID | Material | Categoria | Densidade de partículas kg/m³ | Porosidade | Densidade de referência kg/m³ |
|---:|---|---|---:|---:|---:|
| 0 | Rocha genérica | Sólido consolidado | 2.700 | 0,035 | 2.605,50 |
| 1 | Granito | Sólido consolidado | 2.670 | 0,012 | 2.637,96 |
| 2 | Basalto | Sólido consolidado | 2.970 | 0,025 | 2.895,75 |
| 3 | Calcário | Sedimentar | 2.710 | 0,08 | 2.493,20 |
| 4 | Arenito | Sedimentar | 2.650 | 0,16 | 2.226,00 |
| 5 | Argila | Sedimentar | 2.720 | 0,48 | 1.414,40 |
| 6 | Cascalho | Sólido granular | 2.660 | 0,34 | 1.755,60 |
| 7 | Areia | Sólido granular | 2.650 | 0,40 | 1.590,00 |
| 8 | Sedimentos | Sedimentar | 2.680 | 0,47 | 1.420,40 |
| 9 | Solo mineral | Solo | 2.650 | 0,48 | 1.378,00 |
| 10 | Água | Líquido | Não aplicável | Não aplicável | 998,20 |

A densidade de referência dos sólidos é a densidade aparente seca, obtida por `ρ_partículas × (1 − n)`. Partículas e porosidade são hipóteses fixas aproximadas para a simulação. O catálogo verifica o intervalo de porosidade e a coerência entre as duas densidades. Os valores representam materiais de referência, com variação natural de composição, compactação e origem. [USDA/NRCS, Soil Quality Test Kit Guide](https://www.nrcs.usda.gov/sites/default/files/2022-10/Soil%20Quality%20Test%20Kit%20Guide.pdf) · [British Geological Survey, densidades de rochas](https://earthwise.bgs.ac.uk/index.php/OR/15/065_Appendix_4_-_Bulking_of_soils_%26_rocks_classification_descriptions) · [USGS, porosidade de rochas sedimentares](https://pubs.usgs.gov/bul/1144e/report.pdf)

- Água pura a 293,15 K e aproximadamente 0,1 MPa é a referência fixa do jogo, inclusive para superfícies oceânicas. O catálogo usa 998,2 kg/m³, 4.182 J/(kg·K) e 0,598 W/(m·K). Salinidade, temperatura e pressão poderão alterar essas referências em modelos futuros. [IAPWS SR6-08(2011)](https://iapws.org/technical-guidance/release/LiquidWater) · [NIST, correlações para água líquida](https://www.nist.gov/publications/reference-correlations-thermophysical-properties-liquid-water-01-mpa)
- As condutividades térmicas aproximadas são 3,0 W/(m·K) no granito, 1,9 no basalto, 2,5 no calcário e 2,3 no arenito. Para amostras intactas, o modelo adota resistências aproximadas à compressão/tração de 145/9 MPa para granito e 200/14 MPa para basalto. A variação em campo é maior que a precisão desses valores. [USGS, propriedades térmicas de rochas](https://pubs.usgs.gov/of/1988/0441/report.pdf) · [USGS, resistência de rochas graníticas](https://pubs.usgs.gov/ds/1126/ds1126.pdf) · [CDC/NIOSH, propriedades típicas de rochas](https://stacks.cdc.gov/view/cdc/206929/cdc_206929_DS1.pdf)
- A areia usa permeabilidade intrínseca aproximada de 4 × 10⁻¹² m² e ângulo de atrito interno de 33°. O cascalho usa 35°. As demais propriedades mecânicas, térmicas e de permeabilidade sem valor representativo permanecem desconhecidas. A estrutura aceita coesão em Pa, coeficiente de atrito adimensional e dureza em escala Mohs. A dureza dos agregados cadastrados fica desconhecida. O coeficiente de atrito permanecerá relacionado ao par de materiais no futuro. [USGS, permeabilidades representativas](https://pubs.usgs.gov/bul/1971/report.pdf) · [FHWA, caracterização geotécnica](https://apps.itd.idaho.gov/apps/manuals/Materials/Materials%20References/FHWA-NHI-01-031.pdf) · [Caltrans, parâmetros de solos](https://dot.ca.gov/-/media/dot-media/programs/engineering/documents/structureconstruction/ts/sc-ts-a11y.pdf) · [USGS, escala Mohs](https://www.usgs.gov/media/images/mohs-hardness-scale)

## Fórmulas e unidade de cálculo

A área horizontal é `A = lado × lado`. Para uma camada com espessura `h`, o volume agregado é `V = A × h`. A inclinação entra no algoritmo de espessura e a área continua horizontal. Com porosidade `n`, `V_poros = n × V` e `V_partículas = V − V_poros`. A massa seca é `ρ_partículas × V_partículas`, equivalente ao uso de `ρ_aparente_seca × V`. O núcleo aplica a porosidade uma vez.

A água de superfície segue `V_água = A × profundidade` e `m_água = ρ_água × V_água`. A célula úmida usa cobertura horizontal integral. Solo, substrato e água são volumes separados. Os poros representam espaço carregado de forma seca na massa contabilizada, sem preenchimento hídrico subterrâneo. As funções verificam valores não finitos, intervalos inválidos e estouros. A agregação usa `double`. A profundidade hídrica é somada com compensação numérica.

A altitude e as espessuras estão em m, a área em m², o volume em m³, a massa em kg, a densidade em kg/m³, a porosidade em fração, a temperatura em K e o ângulo de atrito em graus. As conversões da interface usam m³ ou km³ para volume e t ou Mt para massa.

## Estrutura vertical e geração

Cada célula contabiliza **20 m abaixo da superfície original** por padrão. A superfície e o limite inferior são cotas em relação ao nível de referência. A cobertura começa na superfície e termina no topo do substrato. O substrato ocupa o restante até `altitude − profundidade contabilizada`. A exposição do substrato corresponde à cobertura com espessura zero. As espessuras somam a profundidade configurada.

A cobertura usa um fluxo dedicado de ID `0x5354524154415859`, separado dos fluxos geográficos. Um campo OpenSimplex2 fractal em escala de 1.560 m, três oitavas e ganho 0,42 é amostrado em uma grade de oito células junto à rugosidade e à proximidade hídrica. A interpolação bilinear usa coordenadas globais. As bases são 1,65 m para argila, 0,65 m para cascalho, 1,15 m para areia, 2,45 m para sedimentos e 1,25 m para solo mineral. A cobertura varia com o campo sedimentar, diminui com inclinação entre 4° e 39°, rugosidade e altitude relativa e recebe um ajuste pelo substrato. Certos depósitos finos recebem maior espessura quando submersos ou próximos à água. A espessura resultante é limitada à profundidade contabilizada.

## Armazenamento e mapas

- A cobertura é o único acréscimo persistente por célula, com `uint16_t` em centímetros. São **32 MiB** no mundo padrão. O substrato deriva da diferença entre a profundidade e a cobertura. A grade temporária de três floats ocupa cerca de **3,01 MiB** a 4.096 × 4.096 e é liberada após gerar as espessuras.
- O inventário mundial agrega centímetros de cobertura por material e quantidade de células de substrato. O inventário material é calculado a partir dos volumes resultantes. As estatísticas finais são guardadas por mundo. Consultas de célula calculam suas quantidades sob demanda.
- Cinco mapas consultam espessura, densidade aparente seca, porosidade, massa seca e volume superficial de água. Com cobertura zero, densidade e porosidade usam o substrato exposto. A massa seca usa uma escala por célula equivalente a uma densidade seca média de 1.200–3.100 kg/m³ aplicada à coluna configurada. O volume da água usa escala logarítmica com saturação a 40.000 m³. O cache visual continua limitado aos mosaicos do mapa ativo.

O modelo contabiliza uma região finita e agregada. O catálogo e as interfaces entre camadas oferecem pontos de integração para novos horizontes, materiais e transferências futuras. As propriedades térmicas e mecânicas cadastradas são referências estáticas.
