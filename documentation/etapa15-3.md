# Projeto XY 0.15.3 · Metabolismo experimental

[Resultados, desempenho e parecer para 15.4](etapa15-3/medicoes.md) · [Física da célula](etapa15-2.md) · [Catálogo e bancada](etapa15-1.md)

Uma rede configurada continua transformando o estoque real da célula e trocando matéria com o meio enquanto o relógio avança. O jogador prepara o ensaio. Não há rotina de sobrevivência, reposição gratuita de reagentes, formação espontânea de células, divisão, genética ou evolução.

## Operação

1. Abra [Abrir-Dev.cmd](../Abrir-Dev.cmd), entre em um universo e clique nos círculos concêntricos ao lado da molécula. No **Laboratório celular**, abra a quarta aba, **Rede**.
2. Escolha **Aeróbio**, **Sem oxigênio**, **Síntese de componentes** ou **Sem glicose**. **Criar ensaio** cria uma nova célula em meio próprio e pausa o laboratório inteiro. O meio e a célula criados recebem IDs. Os campos da esquerda são parâmetros de criação manual e não descrevem os estoques do ensaio selecionado.
3. Use **+0,25 s** para um único passo local ou **Iniciar** para seguir o universo. **1×** multiplica a escala do mundo. Em um mundo a 60×, um minuto simulado passa em aproximadamente um segundo real. Pause cedo para inspecionar o processo. Fechar o painel não interrompe a simulação. A troca com a bacia requer avanço do relógio do universo.
4. Em **Metabolismo · Histórico**, acompanhe ATP, ADP, AMP, NAD⁺ e NADH em mM. A escala vertical se adapta aos valores. São até 48 amostras, uma no primeiro passo e uma a cada quatro passos processados, com tempos reais da simulação. Há lacunas possíveis em repouso. Role para ver os totais em amol, o saldo de H⁺ e o calor. O ATP no microscópio é o estoque atual. **Bomba** mostra somente o consumo acumulado da bomba de sódio.
5. **Fluxos e limites** mostra velocidade em amol/s, extensão acumulada Σ em amol e ΔG inicial em kJ/mol quando calculado. A condição limitante pode mudar no passo seguinte. Ao romper, a célula deixa de processar e conserva os últimos diagnósticos. **Matéria** detalha as duas soluções. **Balanço** audita o conjunto dos ensaios.
6. Em **Configurar vias**, marque as capacidades desejadas ou selecione um grupo e clique em **Marcar**. Ajuste a capacidade catalítica e clique em **Aplicar**. O grupo Energia inclui os oito primeiros mecanismos, trocas e ATPase de carga. O painel **Transporte** controla separadamente a entrada facilitada de glicose, o canal e a bomba de Na⁺. **Comparar células** usa a célula selecionada no microscópio à esquerda e outro ID à direita. A comparação ocorre no mesmo instante do laboratório, mesmo se as idades forem diferentes.
7. Para comparar dois ensaios da mesma idade, crie os dois antes de iniciar. Para observar falta e reposição, escolha **Sem glicose**, avance, pause e adicione uma dose contabilizada de glicose em **Matéria** com **No meio** marcado. Para testar competição, crie duas células no mesmo meio, habilite os transportadores e configure as respectivas redes. **Esc** salva ou recupera a revisão do universo com a rede e o histórico.

![Histórico e balanços](etapa15-3/01-metabolismo.png)

[Fluxos e bloqueio por falta de O₂](etapa15-3/02-fluxos.png) · [Comparação](etapa15-3/03-comparacao.png) · [Configuração](etapa15-3/04-vias.png)

### Água natural

Selecione um ponto do mapa, escolha a coleta de superfície ou dos poros e clique em **Novo meio**. O sistema retira uma amostra de 100 µL quando há água líquida e precisão suficiente. Crie a célula com condições compatíveis com a amostra. Em **Rede → Configurar vias**, escolha os mecanismos e clique em **Aplicar**. **Conectar à bacia** habilita o contato contínuo para solutos. **Isolar amostra** o suspende. A troca térmica com a origem continua como na 0.15.2.

Para um controle sem suplementação, não prepare cofatores. Para um ensaio com equipamento químico interno, o botão **Preparar cofatores internos** registra uma única carga de ADP, AMP, NAD⁺ e fosfatos antes da conexão em uma célula sem adenilatos nem NAD. A ação não inclui ATP, carbono orgânico ou O₂. A bacia não recebe esses cofatores. A dosagem manual é recusada enquanto a coleta está conectada. Dosar o meio, inserir outros reagentes ou mover uma célula de outro meio para a coleta impede reconectar a coleta. Amostras antigas sem proveniência detalhada permanecem isoladas para solutos. A célula e seus mecanismos têm origem experimental mesmo no controle sem suplementação.

## Inventários, regulação e balanços

O [integrador](../engine/chemistry/metabolism.cpp) usa os estoques esparsos em mol de [Cell](../engine/chemistry/cells.hpp). V varia com a água. n/V em mol/m³ tem o mesmo valor numérico que mM. T vem do calor sensível. O pH vem da especiação do carbonato, fosfato, sulfato e excesso ácido. H⁺ no inventário representa equivalentes analíticos explícitos. O pH determina atividade, não cria um estoque transferível de prótons. A aproximação pode bloquear processos quando um tampão real liberaria mais prótons. Não se usa a reserva da bancada nem se simulam moléculas individuais.

As [reações comuns](../engine/chemistry/biocatalog.cpp) fornecem estequiometria, ΔG°′, ΔH, barreira e rotação. Novas regras são locais à célula. O conjunto da bancada continua com 21 regras. Todos os vetores são conferidos por composição e carga. As energias são parâmetros de simulação em kJ/mol, aproximados e dependentes das formas de referência. A tabela lista os sítios fornecidos por unidade de capacidade em µmol/L de **volume inicial**, conservando a quantidade de sítios durante a osmose.

| Mecanismo | Sítios | Representação |
|---|---:|---|
| Glicólise | 1,4 | Global, inclui fosforilação em nível de substrato. 1 glicose, 2 NAD⁺, 2 ADP e 2 Pi geram 2 piruvatos, 2 NADH, 2 ATP, 2 H⁺ e 2 águas. |
| Fermentação | 1,1 | Piruvato + NADH + H⁺ → lactato + NAD⁺. Pode competir com a cadeia mesmo havendo O₂. |
| Oxidação do piruvato | 0,55 | Piruvato + 3 águas + 5 NAD⁺ → 3 CO₂ + 5 NADH + 4 H⁺. Equivalentes redutores agrupados em NADH. Não há FAD ou ciclo de Krebs explícito. |
| Cadeia, sintase, fuga | 2 / 1 / 0,02 | Oxidase e síntese comuns com trabalho de membrana. Fuga passiva sem produção. |
| Adenilato quinase | 0,35 por sentido | 2 ADP ⇌ ATP + AMP. Os sentidos têm ΔG opostos. Apenas o favorável pode avançar. |
| Hexoquinase | 0,08 | Glicose e ATP produzem G6P, ADP e H⁺. Ramo independente que compete por glicose. G6P não alimenta de novo o rendimento global. |
| Alanina / aspartato | 0,4 / 0,4 | Aspartato + piruvato → alanina + oxaloacetato. Oxaloacetato + NH₄⁺ + NADH + H⁺ → aspartato + NAD⁺ + água. |
| Peptídeo / UMP | 0,3 / 0,3 | Duas glicinas e ATP formam glicilglicina. Uridina + ATP → UMP + ADP + H⁺. Não há leitura de sequência. |
| DPPC / inserção | 0,6 / 2 | Uma montagem consome glicerol, dois palmitatos, fosfocolina, H⁺ e dois ATP. Inserção transfere DPPC disponível para a bicamada. |
| Trocas / ATPase | 1 / 0,38 | Permeabilidades finitas e hidrólise explícita como carga experimental adicional à bomba de Na⁺. |

Parâmetros novos na ordem ΔG°′, ΔH, Ea, kcat e pH ótimo, com energias em kJ/mol e kcat em s⁻¹.

| Regra | ΔG°′ | ΔH | Ea | kcat | pH |
|---|---:|---:|---:|---:|---:|
| Oxidação do piruvato | −45 | 79,5 | 50 | 3 | 7,2 |
| Interconversão de adenilatos | 0 | 0 | 38 | 8 | 7,1 |
| Transaminação modelo | 0 | 0 | 42 | 4 | 7 |
| Formação de aspartato | −18 | −24 | 46 | 3 | 7 |
| Fosforilação de uridina | −15 | −10 | 42 | 5 | 7 |

A oxidação usa a diferença algébrica entre a reação respiratória antiga e cinco oxidases mais vinte sínteses de ATP, dividida por dois. Isso mantém a lei de Hess **no catálogo**. Nenhuma das duas antigas vias respiratórias de rendimento fixo participa da execução intracelular. Não há crédito automático de ATP. Os demais parâmetros novos de cinética, sítios e energias são estimativas de ensaio, sem calibração para uma espécie.

- ΔG = 1000[ΔH − T(ΔH − ΔG°′)/298,15] + RT ln Q em J/mol. R = 8,31446261815324 J/(mol·K). Água tem atividade unitária, H⁺ usa 10^(7−pH) e os demais solutos usam concentração em mol/L dividida por 1 mol/L. Um piso de 10⁻¹² mantém o logaritmo finito. Reagente ausente sempre bloqueia. Domínio catalítico de 273,15 a 323,15 K e pH 3 a 11.
- A proposta é dt × sítios × kcat × mínimo de C/(C+0,1 mM) dos substratos não aquosos exceto H⁺, vezes exp[1000 Ea/R (1/298,15 − 1/T) − 0,5((pH−ótimo)/1,5)²] e 1/(1+ΣC_produtos/4 mM). Nas reações solúveis usa-se também 1−exp(ΔG/RT) quando ΔG<0. A glicólise recebe (1−0,85 EC)/(1+0,25 ATP/ADP), com EC=(ATP+0,5 ADP)/(ATP+ADP+AMP). A inspiração para EC é o [trabalho de Atkinson](https://pubmed.ncbi.nlm.nih.gov/4972613/). Os coeficientes de controle são hipóteses do modelo.
- Cada rede solúvel avalia as propostas sobre o mesmo estado. Aplica o limite individual e divide cada estoque em disputa proporcionalmente, com teto de 96% por etapa. Verifica ΔG no estado final comum e reduz pela metade propostas que cruzam o equilíbrio. Descarta propostas ainda inviáveis após as tentativas. Um produto novo não financia outra proposta solúvel no mesmo lote.
- A ordem entre lotes é transporte da 0.15.2, trocas metabólicas, rede solúvel, cadeia, sintase, fuga, inserção e ajuste osmótico. Isso permite acoplamento no mesmo passo, com erro de separação temporal. O resultado não é invariável a permutações arbitrárias dos lotes. As células de um banho compartilham a reserva com prioridade inicial rotativa. Meios independentes usam os trabalhadores determinísticos da 0.15.2.

## Trabalho eletroquímico

Com Vₘ = potencial interno menos externo, a força reportada é Δp = Vₘ + RT ln(10)(pHₑ−pHᵢ)/F em V. F = 96.485,33212331002 C/mol. Δp negativo favorece entrada. Para ν prótons por evento, positivo para dentro, o custo é νFΔp. A oxidase transforma dois NADH, dois H⁺ e um O₂ em dois NAD⁺ e duas águas, além de exportar **oito** H⁺ disponíveis. A sintase importa **quatro** por ATP. Um deles participa da síntese ADP + Pi + H⁺ → ATP + água. São razões experimentais, sem arquitetura mitocondrial detalhada.

A proposta é limitada pelo estoque, capacidade, sinal de ΔG acoplado e por 92% do limite capacitivo inicial. Até 14 avaliações conferem o pH, ΔG e a direção do fluxo no ponto final. Não se permite síntese sem entrada favorável. A fuga usa o sentido espontâneo. O capacitor contém Q²/(2C). A variação de energia do capacitor e da bicamada é descontada **uma vez** no balanço térmico da célula. O calor de reação usa −ΔH ξ. A dissipação de energia livre é diagnóstica e não se soma como outro calor. O modelo não resolve coeficientes de atividade, custos de construção dos catalisadores, calor de mistura ou transporte de todos os íons. As tensões previstas podem exceder valores fisiológicos.

O mecanismo segue a descrição de [acoplamento quimiosmótico](https://www.ncbi.nlm.nih.gov/books/NBK9885/) e de [gradientes e ATP sintase](https://www.ncbi.nlm.nih.gov/sites/books/NBK26894/). Referências das transformações incluem [adenilato quinase](https://enzyme.expasy.org/EC/2.7.4.3), [aspartato desidrogenase](https://enzyme.expasy.org/EC/1.4.1.21) e [uridina quinase](https://enzyme.expasy.org/EC/2.7.1.48). A transaminação é uma representação líquida idealizada.

## Água, resíduos e dados salvos

O [contato com a bacia](../engine/chemistry/cells.cpp) usa o reservatório de superfície ou dos poros identificado na coleta. Exige pelo menos 99,9% de água líquida. A cada 10 s, a relaxação da diferença de concentração entre dois estoques finitos usa 1−exp(−dt/120 s), ponderada pelas massas de água. A coleta mantém identidade própria. Não há nova retirada de 100 µL por evento. Há troca térmica com constante de 60 s e transporte dos solutos pela [hidrologia](../engine/environment/water.cpp). A água da célula vem do banho por osmose. Não se modela fluxo líquido adicional de água entre a amostra e a bacia.

- KH₂PO₄ pode entrar na coleta a partir do solo ou da água. Para evitar exportar fósforo de origem experimental, não retorna à bacia. O transportador intracelular move K⁺ com H₂PO₄⁻. A conversão automática de todas as formas analíticas para o Pi da glicólise não é resolvida. CO₂, O₂, glicose dissolvida e lactato de sódio podem circular nos dois sentidos. Gases usam permeabilidade de referência 10⁻⁶ m/s na célula. Pares eletroneutros seguem o produto das concentrações, com limite de 10⁻⁷ mol/(m²·s) vezes capacidade. As medições de lactato se referem à forma aniônica. Não há transporte ácido completo.
- Aeração apenas na superfície conectada, uma vez por bacia por evento. A coluna de ar perde a massa de O₂ efetivamente transferida e sua entalpia vai para a água, ou vice-versa. Usa-se equilíbrio de Henry com k₀=0,0013 mol/(kg·bar), parâmetro térmico 1500 K do [NIST](https://webbook.nist.gov/cgi/cbook.cgi?Mask=FFFF&Source=1952HER185&Units=SI), relaxação estimada de 86.400 s e limite de 1% da reserva atmosférica por contato. A precisão de ponto flutuante pode impedir pequenos débitos de uma coluna muito grande. Não há O₂ fabricado para compensá-los.
- Os traçadores acompanham escoamento, infiltração e retorno. As fases sólidas e adsorvidas dos frascos da 0.15.1 continuam segregadas. A conexão não semeia mundos com glicose, nitrogênio reativo ou outros nutrientes. A falta de nutrientes naturais continua possível. Sem homeostase, tensão e pH podem romper uma célula que ainda possui ATP.
- O [formato](../engine/persistence/snapshot.cpp) 1503 usa bloco celular 2 e hídrico 3. Salva a máscara estável, capacidade, acumuladores de reação e transporte, histórico circular, motivos de parada, vínculos, estoques, eventos físicos e prazos de reativação. O potencial é derivado de carga, volume e bicamada. As regras compartilhadas são identificadas pela versão. A leitura anterior inicia sem redes ativas. Não há migração destrutiva dos arquivos ao abrir.
