# Projeto XY 0.14.4 · Equilíbrio ambiental

[Experimento anual](etapa14-4/ano.md) · [Hidrologia e desempenho](etapa14-4/medicoes.md) · [Galeria](etapa14-4/galeria.md)

Abra **Abrir-Dev.cmd** na raiz. Em **Hidrologia**, escolha **Subsolo** ou **Infiltração**. Em **Solo e nutrientes**, escolha **Intemperismo**, **Alcalinidade** ou **Elementos**. O seletor dá acesso aos dez elementos, ao carbono inorgânico e à capacidade tampão. Clique no mapa para consultar origem, unidade, quantidade e histórico local. A página **Habitabilidade** apresenta os perfis físico e de solo e separa impedimentos de medições ausentes.

## Água e terreno

O inventário inicial soma a profundidade gerada em cada célula multiplicada pela área e pela densidade do catálogo. Em cada bacia a inversão da curva `M(z) = ρ A Σ max(z − leitoᵢ, 0)` usa leitos ordenados e somas prefixadas. A lâmina na célula é a diferença positiva entre a cota resolvida e a altitude local. A profundidade média resulta de volume dividido pela área molhada. As duas medidas podem diferir muito em depressões.

Cada trecho fluvial tem uma incisão subcelular igual ao maior valor entre a profundidade média inicial e o excesso da cota volumétrica sobre a margem seca adjacente mais baixa. A mesma translação vale para leito, cota e soleiras. É uma estimativa do canal sub-resolvido, não uma escavação do terreno. A sedimentação desloca o referencial local. Uma cheia posterior pode ultrapassar a margem.

A cada 10 s, ou em dois passos de 5 s sob chuva intensa, a hidrologia mantém evaporação, energia, infiltração, precipitação e drenagem. Um índice de faces por bacia, ordenado por soleira, registra quais passagens cada doador molhado pode alcançar. A fronteira muda quando a lâmina atravessa uma soleira, congela, seca ou reaparece. A cada passo, o cálculo paralelo verifica a carga do vizinho, mesmo com uma fronteira inalterada. Empates não transportam água. A redução por ordem de face mantém a mesma sequência aritmética entre uma e quatro threads. O modo de referência visita o grafo completo. A fronteira ainda percorre as bacias e as palavras das máscaras.

Após o fluxo local, a etapa marinha agrupa faces de oceano por contato lateral submerso com água totalmente líquida. Resolve uma cota comum por inversão da soma das curvas de armazenamento, com até seis iterações e tolerância equivalente a 10⁻¹⁰ m. Se a solução expuser uma soleira interna, mantém o transporte local. Só transfere excedentes contra déficits, com entalpia, solutos e partículas. Não há fonte, dreno nem restauração ao nível zero. Contato diagonal, gelo e passagens secas podem isolar uma área classificada como oceano. A aproximação de equilíbrio rápido omite marés, ondas e tempo finito de propagação oceânica.

## Subsolo e minerais

As bacias preexistentes representam o solo ativo até 20 m. A cada hora, o scheduler consulta até duas camadas entre 20 e 100 m amostradas na coluna do ponto baixo. A capacidade é espessura × área da bacia × porosidade × ρ. Só uma bacia que começa a receber água precisa de um registro de aquífero. Mundos rasos não ganham camadas fictícias. Edições de permeabilidade do estrato têm precedência.

Usa-se a [lei de Darcy](https://pubs.usgs.gov/wsp/2208/report.pdf#page=29) com condutividade `K = k ρ g / μ` em m/s e viscosidade constante de 0,001 Pa·s. A ligação vertical usa a menor condutividade dos meios em série, gradiente gravitacional unitário e espaço livre no destino. O fator de condutividade do solo é o cubo da saturação relativa à retenção, limitado a um. O fluxo não excede água líquida × saturação. A segunda camada recebe apenas excedente acima de 15% da capacidade da primeira. Se a carga estimada da camada interceptar o vale, o gradiente de saída usa a diferença para a cota local dividida pela profundidade, limitada a transferência a 10% do estoque por hora. Toda transferência leva entalpia e a fração correspondente dos solutos neutros. Os traçadores iônicos de bancada permanecem no sistema superficial. Não há fluxo lateral profundo, aquecimento geotérmico da água ou malha 3D.

Permeabilidades intrínsecas **estimadas** em m², por ordem do catálogo. Rocha genérica 10⁻¹⁸, granito 10⁻¹⁹, basalto 10⁻¹⁶, calcário 10⁻¹⁴, arenito 10⁻¹³, argila 10⁻¹⁸, cascalho 10⁻¹⁰, areia 4×10⁻¹², sedimento 10⁻¹⁵ e solo mineral 10⁻¹³. São hipóteses de material efetivo, com ampla incerteza por fraturamento e textura. A [referência hidrogeológica do Oregon](https://www.oregon.gov/oha/PH/HEALTHYENVIRONMENTS/DRINKINGWATER/SOURCEWATER/Documents/swp/wellhead-protect-3.pdf#page=28) contextualiza a variação por material. A versão anterior só tinha valor para a areia.

A [alteração mecânica por temperatura e congelamento](https://www.nps.gov/subjects/erosion/weathering.htm) transfere mineral da película exposta para detritos. A fração horária é limitada a 5% e usa `área relativa × (2×10⁻⁶ |ΔT| + 0,002 S I)`, com S igual à saturação e I indicando uma passagem pelo ponto de fusão. A área relativa aumenta com a porosidade e diminui com a resistência. A dissolução dos acessórios pondera os detritos por oito e usa `exp[0,04(T−298,15)] √S` e acidez `10^[0,35(7−pH)]` limitada a 0,1–30. As taxas de referência são 0,02/dia para anidrita e 0,0001/dia para os demais. A precipitação devolve excesso ao sedimento local. A erosão e o transporte das cinco classes granulares continuam ativos. Detritos acessórios depositados ficam no local até dissolverem. Coeficientes cinéticos e limites de mobilidade são hipóteses de simulação.

## Inventários e ciclos abióticos

A coluna geológica original mostra a parte identificada no catálogo por célula. O estoque da bacia separa matriz ativa, reserva reativa, detritos, solução dos poros, adsorção, água superficial e subsolo. O ar corresponde à coluna atmosférica. São escalas diferentes. A referência original não se soma aos estoques atuais. A disponibilidade potencial é uma projeção sobre a solução, não outra reserva de matéria.

A película reativa preexistente considera até 5 mm de calcário e 1 mm de granito ou basalto. Uma hipótese mineralógica subdivide **apenas a fração antes não identificada** do primeiro milímetro exposto. A reserva inicial em mol é massa da película × fração / massa molar. A quantidade sai do estoque não identificado antes de ser classificada. Material soterrado permanece fora da oferta.

| Fase acessória | Fórmula | Granito | Basalto | Calcário | Teto de referência, mol/kg |
|---|---|---:|---:|---:|---:|
| Hidroxilapatita | Ca₅(PO₄)₃OH | 0,10% | 0,10% | 0,01% | 10⁻⁶ |
| Anidrita | CaSO₄ | 0 | 0 | 0,05% | 2×10⁻⁴ |
| Goethita | FeOOH | 0,04% | 0,50% | 0,04% | 10⁻⁹ |

Os percentuais são hipóteses locais, sem calibração por jazida. Os tetos de apatita e goethita variam com a acidez. A adsorção usa sítios proporcionais à argila, 0,001 mol/m² vezes a fração de argila, meia-saturação de 10⁻⁶ mol/kg e relaxação de seis horas. A solução positiva do balanço finito de Langmuir reparte o fósforo entre sólido adsorvido e água sem esgotar arbitrariamente a solução. Retém-se a unidade neutra completa, incluindo o cálcio. A [síntese do USGS sobre fósforo](https://pubs.usgs.gov/fs/2012/3004/) descreve adsorção e precipitação. O sulfato viaja em pares neutros e pode voltar a precipitar. Não há reações redox de enxofre ou ferro.

A troca de CO₂ e N₂ com água superficial e poros usa `kH(T) = kH(298,15) exp[B(1/T − 1/298,15)]`. Os pares de parâmetros em mol/(kg·bar) e K são [CO₂, 0,034 e 2400](https://webbook.nist.gov/cgi/cbook.cgi?ID=C124389&Mask=10) e [N₂, 0,00060 e 1300](https://webbook.nist.gov/cgi/cbook.cgi?ID=C7727379&Mask=10). A troca relaxa em um dia, diminui em poros saturados e debita ou credita massa e calor sensível do ar. O carbono inorgânico inclui CO₂ e carbonatos. A capacidade cinética de dissolução da calcita admite até um mol adicional por mol de CO₂ dissolvido, limitado a 0,001 mol/L extra. É uma aproximação de mobilidade, sem cálculo de atividade mineral completa.

N₂ dissolvido permanece molecular. Nitrato preexistente pode dissolver, precipitar e circular. O motor ainda não representa uma fonte energética de fixação abiótica, como descargas elétricas. Não há conversão espontânea em nitrato nem deposição de nitrogênio reativo inventada. H e O incluem a água líquida na estimativa de disponibilidade. C, N, P, S, K, Ca, Mg e Fe dependem da solução. Temperatura, diluição, retenção e pH modulam a fração potencial. A projeção não mede assimilação biológica.

## pH, estabilidade e persistência

O sistema resolve a carga em mol/kg de água líquida com autoionização da água, carbono inorgânico, três dissociações do fosfato, bissulfato, acidez explícita e contracargas. O pKw é interpolado entre 14,95, 14,00 e 13,26 a 0, 25 e 50 °C. Constantes diluídas a 25 °C aproximadas a partir da [base PHREEQC do USGS](https://raw.githubusercontent.com/usgs-coupled/phreeqc3/master/database/phreeqc.dat). Os pKa usados são aproximadamente 6,35 e 10,33 para carbono, 2,17, 7,21 e 12,35 para fósforo e 1,99 para bissulfato.

A bisseção geométrica em [10⁻¹⁴, 1] usa 46 iterações e aceita resíduo absoluto inferior a 10⁻¹¹ eq/kg. Alcalinidade é expressa em eq/kg, relativa a H₂PO₄⁻, e o tampão é a derivada numérica da carga em ±0,001 pH. Apenas os estoques formais são persistidos, sem duplicar as espécies calculadas.

| Estado | Interpretação |
|---|---|
| Calculado | Solução suportada dentro dos limites e sem aproximação adicional de mineral ou temperatura. |
| Estimado | Constantes a 25 °C aplicadas a mais de 1 K de distância em solução tamponada ou presença de silicatos ou ferro simplificados. |
| Indeterminado | Falta líquido, o traçador não é suportado, os dados são inválidos ou a convergência falhou. |
| Fora do domínio | T fora de 273,15–323,15 K, contagem efetiva de íons, carbono ou acidez acima de 0,01 mol/kg, raiz fora do intervalo ou pH fora de 2–12. |

Os perfis mantêm água líquida ≥0,01 kg/m², 273,15–323,15 K, 50–150 kPa, umidade relativa 5–120%, irradiância 0–1500 W/m² e mínimos de pressão parcial. O perfil de solo exige ainda pH 5–8,5, sais ≤0,01 mol/kg, 10⁻⁹ mol/m² de cada um entre N, P, S, K, Ca, Mg e Fe, 24 h de histórico, amplitude térmica ≤40 K e química ≤1 pH. A amplitude química acumula observações horárias consecutivas válidas e reinicia se a solução ficar indeterminada. Uma incompatibilidade conhecida tem precedência sobre dados ausentes.

No mapa regional de habitabilidade, a maior bacia de cada região fornece todas as evidências locais. O clique e o ensaio anual avaliam a bacia específica, com temperatura superficial, ar e radiação da região. O pH é o dos poros. Não se somam nutrientes de bacias separadas para o veredito. As camadas novas amostram uma bacia por pixel em um mapa de até 1024 por eixo. A inspeção usa a coordenada exata. A vegetação continua apenas visual.

O bloco de solo 3 preserva estoque, energia, reservatórios esparsos, detritos, sorção, histórico e contadores. Carregamentos anteriores a 1404 reconstituem os acessórios da fração não identificada com subsolo vazio e histórico químico novo. Os índices derivados são reconstruídos. O arquivo original não é regravado pela leitura. A validação compara água, calor, cada gás incluindo a fase dissolvida, fórmulas minerais e sedimentos contra suas origens. O orçamento energético é térmico, com fluxos de contorno e calor sensível. Calores de dissolução, trabalho gravitacional, especiação de metais, correções de atividade e transporte 3D permanecem fora do modelo.
