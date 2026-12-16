# Biomas e vegetação potencial · 0.14.0

> Este documento registra a etapa original. Consulte as [alterações da versão 0.14.1](etapa14-1.md) para os critérios e limites atuais.

## Explorar o mapa

Em **Mapa natural**, aproxime com a roda do mouse. **Vegetação** alterna a camada visual e a superfície mineral anterior. **Noite** aplica a iluminação solar à vista natural. Em **Biomas potenciais**, clique na célula para ler a classe, a base climática, a cobertura e o potencial de copas. O painel de inspeção tem rolagem. **Geologia**, **Clima**, **Tempo** e **Solo** dão acesso às condições usadas na interpretação.

A classificação expressa uma possibilidade ambiental. Nenhuma árvore, folha ou flor constitui matéria do universo. A camada visual não cria organismos, consome água ou nutrientes, realiza trocas de gases nem entra nos fluxos de calor, na evaporação ou no albedo físico. Pode ser substituída mantendo a consulta de habitat. A geração e o passo físico funcionam sem câmera e sem texturas.

## Como ler as estimativas

A [classificação](../engine/environment/biomes.cpp) distingue um estado regional persistente e uma consulta espacial de 10 m. A região é a mesma coluna usada no [clima](clima.md). O início usa a temperatura do terreno, umidade estimada m entre zero e um, propriedades físicas e fertilidade do [solo](solo.md) e altitude da coluna. A umidade relativa estimada vale 0,30 + 0,64 m. A estimativa anual de chuva é 2.100 m^1,5 em mm. A amplitude inicial em °C é 0,7 × inclinação axial em graus × |sen(latitude)|. Estas relações empíricas apenas inicializam o diagnóstico. Nenhuma delas adiciona chuva ou vapor à simulação.

A cada seis horas simuladas o sistema considera médias ponderadas pelo tempo, umidade, disponibilidade hídrica (70% da oferta média e 30% da saturação do solo), precipitação anualizada e amplitude das temperaturas médias dos períodos com pelo menos um dia de amostras. A estimativa anual observada é limitada a 6.000 mm para o classificador. A fração de observações cresce de zero a um em 360 dias. Não se preenche o passado. O indicador de clima consolidado significa que o histórico já alcançou essa duração. O habitat ainda pode estar em transição.

Uma nova condição regional exige 28 avaliações consecutivas com a mesma classe candidata. Mudar a candidata reinicia a contagem. Só após essa confirmação são publicados os parâmetros e a nova revisão visual. Em condições estáveis há uma revisão por semana. O [bloco 13](persistencia.md) mantém inclusive uma contagem incompleta. As versões anteriores calculam a primeira estimativa na leitura. O processo não requer regravar o arquivo original.

## Critérios

A distribuição no plano de temperatura e precipitação segue a ideia dos [diagramas de Whittaker](https://tahoe.ucdavis.edu/sites/g/files/dgvnsk4286/files/inline-files/Activity%20long%20descriptions%20and%20write%20ups%202023%20-%20Copy.pdf#page=5). Usei os limiares de aridez e sazonalidade de [Köppen–Geiger descritos por Beck et al.](https://www.nature.com/articles/sdata2018214) como referência. As regras abaixo são uma adaptação para poucos dados em uma região de 40,96 km de lado, sem a série mensal de uma classificação formal.

T é a média em °C, A a amplitude sazonal e P a chuva em mm/ano. Com umidade U, disponibilidade de água H, estrutura do solo S e fertilidade F normalizadas, uso Pₑ = P × (0,64 + 0,20 U + 0,16 H) × (0,88 + 0,17 S + 0,10 F) e D = máx(220, 20 T + 140). As regras têm a seguinte prioridade.

| Classe | Critério, após excluir as anteriores |
|---|---|
| Aquático | Água superficial na geografia de referência |
| Manguezal ou costa | Terra vizinha ao oceano, próxima do nível do mar. Manguezal se T ≥ 20, T − A/2 ≥ 15, H > 0,70 e declive ≤ 4° |
| Alpino | Acima de 1.700 m e T < 8 |
| Rochoso | Declive > 38° ou S < 0,09 com declive > 14° |
| Tundra | T < 1 ou T + A/2 < 7 |
| Pântano | H > 0,86, U > 0,77 e declive ≤ 3° |
| Deserto quente ou frio | Pₑ < D/2, quente se T ≥ 18 |
| Estepe | Pₑ < D |
| Floresta tropical ou savana | T ≥ 19 e T − A/2 > 14. Floresta se Pₑ > 1.400 |
| Pradaria | Pₑ < 750 + 8 A |
| Floresta boreal | T < 8 ou T − A/2 < −3 |
| Floresta temperada | Demais condições |

O litoral de referência usa adjacência ao oceano e desnível inferior a 12 m. A classe [manguezal](https://oceanservice.noaa.gov/facts/mangroves.html) indica a possibilidade de abrigo em costa quente. Marés e tolerância real à salinidade não são calculadas. A água perto da superfície influencia o habitat com o tempo, mas o contorno detalhado de rios e lagos segue a geografia inicial. Use o mapa de profundidade da água para o nível simulado atual. A mudança lenta de habitat evita reclassificar a paisagem após uma inundação passageira.

## Transições e desenho

A interpolação cúbica suave entre centros regionais precede a classificação local. A temperatura recebe uma correção de −6,5 °C por km de diferença de cota. A drenagem, a disponibilidade regional, o declive e o tipo de terreno pesam na umidade e na pedregosidade. A densidade cai em extremos térmicos e substratos desfavoráveis. Dois campos contínuos em escalas de 130 e 50 m variam clareiras, rochas e sombreamento. A posição de uma árvore nunca define o bioma.

O [rasterizador](../engine/environment/pixel_art.cpp) desenha primeiro água, margens, solo, musgo e gramíneas. Em seguida entram pedras com líquens, arbustos, samambaias, flores, cactos e vegetação aquática rasa. As copas ficam por cima, com palmeiras, coníferas, árvores de copa larga e formas achatadas na savana. A paleta do mapa de classes recebe 18% da cor do terreno. Os sprites são simbólicos e não têm escala botânica. O alinhamento em degraus de alguns rios é herdado da malha hidrográfica.

Na visão geral há uma amostra de até 384 pixels por eixo. O nível intermediário agrupa quatro chunks por eixo. Em detalhe, cada célula recebe 16 × 16 pixels nos chunks padrão de 32 células. Os desenhos que passam da borda são repetidos e recortados usando coordenadas globais, a mesma seed visual e ordem de composição. O [cache](../game/rendering/terrain_view.gd) limita o detalhe a 96 texturas entre visíveis e recentes. A geração incremental para após oito texturas ou após cruzar o orçamento de 3 ms de geração no mapa com vegetação. Uma textura pode ultrapassar o orçamento. Durante o carregamento aparece a visão geral. Uma troca de mapa, mundo ou revisão invalida as texturas. O shader mantém o ciclo de iluminação. Não há um nó Godot por planta.

## Galeria

[Capturas geradas no Godot](../tests/biome_gallery.gd) com a simulação pausada no início e a iluminação noturna desligada. A busca amostrou uma grade de 32 em 32 células e escolheu locais com cobertura ou classes de interesse. A seleção foi feita sobre o mundo gerado, sem alterar seus valores. Cada legenda identifica o centro da captura. Há outras classes ao redor.

![Floresta temperada e margem de um rio junto a uma área aquática](etapa14/a-arvores.png)

| Seed | Mapas e escalas | Ambientes em detalhe |
|---|---|---|
| 425729344589 | [Mapa natural](etapa14/a-natural.png) · [Biomas](etapa14/a-biomas.png) · [2×](etapa14/a-regional.png) · [8×](etapa14/a-medio.png) · [18×](etapa14/a-arvores.png) · [Mesmo lugar sem vegetação](etapa14/a-sem.png) | [Pântano](etapa14/a-clareira.png) · [Floresta tropical](etapa14/a-ambiente-0.png) · [Deserto quente](etapa14/a-ambiente-6.png) · [Alpino](etapa14/a-ambiente-11.png) |
| 1739 | [Mapa natural](etapa14/b-natural.png) · [Biomas](etapa14/b-biomas.png) | [Floresta temperada](etapa14/b-arvores.png) · [Pântano](etapa14/b-clareira.png) · [Pradaria](etapa14/b-ambiente-4.png) · [Estepe](etapa14/b-ambiente-5.png) |

[Mapas climáticos](etapa12-medicoes.md) · [Testes e comparação entre versões](etapa14-medicoes.md)
