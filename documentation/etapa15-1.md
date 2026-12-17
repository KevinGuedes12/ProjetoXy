# Projeto XY 0.15.1 · Fundação bioquímica

[Ensaio controlado](etapa15-1/01-rede.png) · [Balanço](etapa15-1/02-balanco.png) · [Amostra e membrana](etapa15-1/03-amostra.png) · [Medições, testes e parecer para 15.2](etapa15-1/medicoes.md)

A bancada trabalha com quantidades agregadas em frascos. Toda adição vem de um comando do usuário, de um ensaio predefinido acionado por ele ou de uma transferência debitada da origem. A versão não cria organismos, material genético funcional, populações ou metabolismo autônomo.

## Como usar

1. Execute [Abrir-Dev.cmd](../Abrir-Dev.cmd), entre em um universo e clique no ícone de molécula ao lado do frasco na barra inferior.
2. Para o ensaio demonstrativo, escolha **Novo ensaio · Glicólise + fermentação**. O botão cria um frasco de 1 L a 298,15 K e pH 7, com 1 mmol de glicose e 2,5 mmol de cada um dos reagentes ADP, hidrogenofosfato e NAD⁺. A rede recebe 1 e 1,5 µmol de sítios dos dois catalisadores, respectivamente. Não recebe O₂.
3. Clique em **Iniciar rede**. Verifique o ATP formado e role o inventário para ver piruvato e lactato. Selecione outra via para ver seu diagnóstico. **Pausar** interrompe todos os experimentos. O relógio do mundo e o Turbo mantêm seus controles próprios. A velocidade multiplica a escala de tempo global. Fechar o painel mantém o estado de execução.
4. Para um ensaio manual, defina volume, temperatura e pH antes de **Criar**. Escolha o frasco pelo número. **Adicionar** registra a dose no inventário de entrada. **Importar** retira a dose de um reservatório do laboratório químico anterior, quando ele contém o soluto compatível, por exemplo O₂. O calor sensível acompanha a transferência. Aponte para a descrição do composto para ver os dados térmicos de referência.
5. Selecione uma via, ajuste os µmol de sítios e marque **Na rede** para incluí-la no próximo ciclo automático. **Aplicar** substitui a quantidade de sítios dessa via no frasco. Zero desativa a catálise. **Executar só esta reação** aplica os valores e executa até 0,25 s locais, com a rede pausada. O tempo da bancada soma intervalos de rede e passos manuais bem-sucedidos. As setas de ATP mostram produção e consumo acumulados em reações do frasco, e o inventário mostra o estoque atual, que inclui transferências.
6. Para observar difusão, crie outro frasco, escolha o soluto e o destino, defina condutância em mL/s e tensão em mV, clique em **Ligar frascos** e inicie a rede. Fluxo zero remove a ligação. A aba **Ambiente** mostra concentrações nos dois lados e o gradiente.
7. Para observar transporte hídrico, selecione uma célula no mapa, reabra o painel e use **Enviar amostra** com uma dose que exista no frasco. Selecione a bacia desejada no mapa para inspecioná-la. A dose sai do frasco. A hidrologia da bacia determina o transporte do traçador experimental. O estoque natural permanece isolado.
8. Use **Esc** para salvar uma revisão do universo. Ao carregá-la, o relógio volta em pausa e o laboratório fica disponível no mesmo ícone. A revisão guarda os frascos, vias, transferências, amostras e balanços. A seleção visual e os campos ainda não aplicados são locais à janela.

## Catálogo e proveniência

O [catálogo exportado](etapa15-1/catalogo.tsv) contém 104 espécies, incluindo os 23 IDs da química anterior. As [81 entradas adicionais](../engine/chemistry/bio_molecules.inc) começam em 100. As colunas de composição usam número atômico e contagem. O motor deriva a massa em kg/mol com os pesos da [tabela existente](../engine/chemistry/elements.inc). O arquivo e a interface mostram g/mol. O ID identifica isômeros mesmo quando a fórmula coincide.

| IDs | Famílias |
|---|---|
| 1–23 | Água, gases, glicose, H⁺, sais, íons e minerais legados |
| 100–119 | Vinte aminoácidos proteinogênicos, com microestados de carga fixos |
| 120–125 | Frutose, ribose, maltose, sacarose, galactose e desoxirribose |
| 130–136 | Glicerol, três ácidos graxos desprotonados, fosfocolina, DPPC e DPPE |
| 140–144, 150–154 | Cinco bases e cinco nucleosídeos |
| 160–169 | AMP, ADP, ATP e outros nucleotídeos |
| 170–173 | Pares NAD⁺/NADH e NADP⁺/NADPH |
| 180–186 | Pi, PPi, sulfato, hidrogenossulfeto, nitrito, ureia e di-hidrogenofosfato |
| 190–204 | Piruvato, acetato, lactato, etanol, intermediários fosforilados, ácidos do ciclo e acetil-CoA |
| 210–211 | Glicilglicina e dinucleotídeo pApA |

**Conhecido ou calculado.** A fórmula e a carga representam uma forma iônica escolhida. Os sinais convencionais nos nomes dos cofatores não dão necessariamente a carga líquida. Exemplos conferidos no ChEBI incluem [ATP⁴⁻](https://www.ebi.ac.uk/chebi/CHEBI%3A30616), [NAD oxidado de carga −1](https://www.ebi.ac.uk/chebi/CHEBI%3A57540), [NADH²⁻](https://www.ebi.ac.uk/chebi/CHEBI%3A57945) e [NADPH⁴⁻](https://www.ebi.ac.uk/chebi/CHEBI%3A57783). Pi é HPO₄²⁻. O PO₄³⁻ legado tem outro ID. Não há titulação de todos os grupos funcionais.

As entalpias de formação disponíveis no legado conservam sua convenção de fase. Acrescentamos valores selecionados do NIST para [glicina sólida](https://webbook.nist.gov/cgi/cbook.cgi?ID=C56406&Mask=2), [glicerol líquido](https://webbook.nist.gov/cgi/cbook.cgi?ID=C56815&Mask=2), [etanol líquido](https://webbook.nist.gov/cgi/cbook.cgi?ID=C64175&Mask=2), [ureia sólida](https://webbook.nist.gov/cgi/cbook.cgi?ID=C57136&Mask=2) e [sacarose sólida](https://webbook.nist.gov/cgi/cbook.cgi?ID=C57501&Mask=2). São metadados em J/mol. A fase pura não substitui o estado aquoso na cinética.

**Estimado ou desconhecido.** O sinal “?” indica ausência no modelo. As solubilidades positivas, as constantes de transporte, os parâmetros de catálise e as entalpias das vias são hipóteses de simulação. A falta de um teto de solubilidade permite dissolução progressiva sem saturação explícita. O cadastro não é uma base avaliada de constantes termodinâmicas. Nem todas as espécies têm uma via implementada.

## Reações e energia

A [tabela das 21 vias](etapa15-1/reacoes.tsv) registra os coeficientes assinados por ID, os sítios necessários, os elétrons transferidos formalmente entre reagentes, as condições e os parâmetros. Os termos negativos são reagentes. O [catálogo de regras](../engine/chemistry/biocatalog.cpp) e os [ensaios](../tests/biochemistry_tests.cpp) verificam a soma inteira de cada elemento e da carga. Os elétrons de oxirredução já estão incluídos nas formas químicas. Não existe um segundo estoque livre de elétrons.

| Vias | Agregação adotada |
|---|---|
| 1–2, 6–8, 20–21 | Hidrólise de ATP e ADP, controle negativo da síntese isolada, oxidação de NADH com ou sem produção de ATP, transferência a partir de PEP e fosforilação da glicose |
| 3–5 | Uma transformação líquida da glicose em dois piruvatos, com dois ATP e dois NADH. Fermentação láctica recicla NAD⁺ sem O₂. A oxidação de dois piruvatos agrega descarboxilação, ciclo e cadeia, com rendimento fixo de 20 ATP e consumo de cinco O₂ |
| 9–10 | Isomerização de hexose-fosfato e transferência de equivalentes redutores entre pares de cofatores |
| 11–12 | Ativação e montagem de DPPC com dois ATP e hidrólise agregada das ligações |
| 13–15 | Controle negativo de condensação, formação de um dipeptídeo por ligase modelo com um ATP e hidrólise |
| 16–19 | Ligação entre AMP e ATP com saída de PPi, hidrólises de pApA, PPi e maltose |

A glicólise global usa o saldo líquido. Não exige o investimento transitório de ATP das etapas reais. O rendimento oxidativo e a ligação peptídica são simplificações, sem cadeia de transporte de elétrons resolvida, ribossomo ou organelas. As vias dirigidas podem compartilhar substratos. Não some a via global com etapas parciais esperando que o motor as reconheça como uma única via. Referências conceituais em [Glycolysis](https://pmc.ncbi.nlm.nih.gov/articles/PMC8091952/), [How Cells Obtain Energy from Food](https://www.ncbi.nlm.nih.gov/sites/books/NBK26882/) e [Metabolic Energy](https://www.ncbi.nlm.nih.gov/sites/books/NBK9903/).

### Convenções de cálculo

- Temperatura em K, quantidades em mol e volume fixo em L. O intervalo aceito é 273,15–323,15 K e pH 3–11. A capacidade térmica é a da [água do motor](../engine/materials/water_thermal.hpp), 4180 J/(kg·K), com 1 kg/L. Cada frasco começa com 55,5 mol/L de água e uma reserva contábil de 0,30 mol/L de equivalentes H⁺. O tampão linear usa pH = pH inicial − ([H⁺ de reserva] − 0,30)/0,04. Essa reserva representa prótons trocáveis. A carga explícita mostrada inclui a reserva e os solutos, com contracargas do meio omitidas. O teste de conservação usa a variação relativa às entradas. Não se infere tensão elétrica dessa carga.
- Na [implementação](../engine/chemistry/biochemistry.cpp), ΔG = 1000[ΔH − T(ΔH − ΔG′₇)/298,15] + RT Σνᵢ ln aᵢ em J/mol. ΔH e ΔG′₇ estão em kJ/mol. R = 8,31446261815324 J/(mol·K). Atividades ideais usam c/(1 mol/L), água unitária e H⁺ relativo a pH 7 com 10^(7−pH). O piso 10⁻¹² regulariza logaritmos de produtos ausentes. Um reagente ausente bloqueia a reação, inclusive água. O piso pode tornar ΔG inicial muito negativo. Não há correção de força iônica, Mg²⁺ ou capacidade térmica de reação. A [documentação do eQuilibrator](https://equilibrator.weizmann.ac.il/static/classic_rxns/faq.72baddeb0cc9.html) explica as condições de referência e as limitações de dados bioquímicos.
- Para ATP + H₂O → ADP + Pi + H⁺, adotamos ΔG′₇ de −30,5 kJ/mol como [referência convencional](https://pmc.ncbi.nlm.nih.gov/articles/PMC12843986/). A via inversa recebe o sinal oposto. Os demais números da tabela servem ao modelo, inclusive o ΔH de −20 kJ/mol da hidrólise. A síntese isolada e a condensação sem ativação permanecem bloqueadas mesmo se o piso numérico favorecer produtos-traço. As vias acopladas consomem efetivamente PEP ou NADH e O₂, ou outro doador especificado. O custo de ATP sai do inventário pela equação completa.
- A velocidade inicial em mol/s é kcat × mol de sítios × mínimo de c/(0,0005+c) entre substratos, exceto água e H⁺, × exp[(1000 Ea/R)(1/298,15−1/T)] × exp[−0,5((pH−pH ótimo)/1,5)²] × (1−exp(ΔG/RT)). Só se aplica com ΔG negativo, mecanismo e catalisador. É uma saturação simplificada com correção de Arrhenius. Os sítios representam capacidade catalítica externa, sem massa de enzima sintetizada. [Catalysis and the Use of Energy by Cells](https://www.ncbi.nlm.nih.gov/books/NBK26838/) fundamenta a separação entre catálise e equilíbrio.
- A extensão ξ respeita o reagente limitante. Se o passo cruzaria o equilíbrio ou os limites térmicos e de pH, até 44 bisseções limitam ξ com o estado final previsto. O monitor mostra a taxa instantânea e as extensões acumuladas. A integração é sequencial por ID de via, sem solução simultânea de equilíbrio ou reversibilidade universal.
- O calor entregue ao frasco é −1000 ΔH ξ em J. ΔG determina direção e afeta a taxa. Não é somado ao calor. O resíduo térmico soma mudança sensível, entalpia das transformações e o débito das trocas externas. A API de transferência térmica debita o reservatório experimental preexistente. A energia de formação absoluta do conjunto permanece desconhecida.

## Ambiente e arquitetura

A simulação reutiliza o período químico do scheduler, 15 ticks a 60 Hz, e os prazos da hidrologia. O Turbo respeita as próximas ativações. A renderização consulta os resultados. A lista ativa contém frascos com canal habilitado e sítios positivos. As ligações e amostras usam suas próprias listas esparsas. Estoques por frasco são vetores ordenados com IDs de 16 bits. Não há vetor bioquímico por célula geográfica.

A membrana seleciona um soluto por ligação. A igualdade de potenciais usa a temperatura média e Δμ = RT ln(cB/cA) + zF(VB−VA), com [F do catálogo](../engine/chemistry/catalog.hpp) em C/mol. A razão de equilíbrio é exp(−zFΔV/RT), conforme a [relação de Nernst](https://goldbook.iupac.org/terms/view/09068). A fração relaxada por intervalo é 1−exp[−dt L(1/VA+1/VB)], com condutância volumétrica L em L/s e volumes VA, VB em L. O campo é imposto por uma fonte ideal externa. O ensaio não calcula trabalho elétrico da fonte, capacitância, osmose, fluxo de prótons livres ou dissipação por mistura. O fechamento de energia testado cobre reações e calor sensível. Não há ATP gerado por uma tensão informada.

A bacia recebe uma alíquota **experimental** associada ao seu ID. O motor lê água líquida, temperatura e pH dos poros, com substituição de pH desconhecido por 7 só no ensaio. Cada face submersa troca soluto por relaxação proporcional a 1−exp(−0,01 dt/lado²), com dispersividade efetiva de teste em m²/s. O transporte advectivo usa a fração real de água que sai na hidrologia e no ajuste marinho. Sólidos e adsorvidos ficam na origem. O traçador não acompanha aquíferos profundos ou evaporação. A [geoquímica da 0.14.4](etapa14-4.md) mantém a escassez de nutrientes, o N₂ molecular e a ausência de uma nova fonte de nitrogênio reativo.

No ensaio, a escala térmica é exp[0,025(T−298,15)] com T limitado a 250–350 K. Dissolução e adsorção relaxam a 0,15 e 0,01 s⁻¹ vezes essa escala. A fração adsorvida alvo é (0,02 + 0,4 fração de argila)(1 + 0,03|pH−7|), limitada a 0,8. A capacidade dissolvida usa os limites do catálogo vezes o volume líquido e a escala térmica. Excesso precipita. No seco, a fração dissolvida passa a sólida. A única degradação ambiental é maltose + água → duas glicoses com reserva de água debitada do frasco, ΔG favorável e taxa de teste 10⁻⁶ s⁻¹ × escala × (1 + |pH−7|). O calor vai ao banho experimental. As taxas não representam meias-vidas medidas.

O [contrato em C++](../engine/chemistry/biochemistry.hpp) expõe frasco, estoque, canal, membrana e descritores compartilhados de polímeros. Os dois dímeros têm resíduos, tipo de ligação e regras de montagem e clivagem. O [bloco de persistência](../engine/persistence/snapshot.cpp) v1 registra estoques, entradas, extensões, calor, tempo, vínculos, estados de execução e amostras. Reconstrói a lista ativa ao ler. Revisões anteriores a 1501 recebem bancada vazia. A compatibilidade é de leitura de versões antigas no programa novo.
