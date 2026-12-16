# Solo e nutrientes · 0.13.0

> Este documento registra a etapa original. Consulte as [alterações da versão 0.14.1](etapa14-1.md) para os critérios e limites atuais.

## O que consultar

Escolha uma célula e abra **Laboratório → Solo**. Selecione um dos dez elementos para comparar matriz inacessível, reserva reativa, fração dissolvida, fração potencialmente disponível e átomos da água dos poros. A parcela disponível já faz parte da dissolvida. Água não é uma segunda fonte de sais. O laboratório permite adicionar, em mol, KNO₃, MgSO₄, KH₂PO₄ ou FeSO₄ com registro de entrada. A operação altera o universo. Um sal depositado em solo seco permanece sólido.

Os oito mapas usam a região atmosférica. A inspeção local mostra a bacia selecionada. A textura dominante, a umidade volumétrica, o índice de fertilidade, os nutrientes disponíveis, o pH, a permeabilidade, a saturação e o total removido podem ter valores diferentes da média regional. Cinza no mapa de pH indica ausência de estimativa.

## Inventário e textura

A [agregação](../engine/environment/drainage.cpp) aproveita a construção do grafo hídrico. Cada amostra de cobertura e substrato contribui com área × espessura × densidade seca do [catálogo](../engine/materials/material_catalog.cpp). A massa de cada mineral vem da composição já conhecida do material. Sua fórmula determina quantos mols de C, H, O, N, P, S, K, Ca, Mg e Fe estão identificados. As proporções desconhecidas permanecem sem atribuição. Um zero representa ausência de estoque identificado naquela forma, sem excluir a ocorrência real do elemento. O painel separa hidrogênio e oxigênio da água dos demais estoques.

O [perfil](../engine/environment/soil.cpp) aplica frações texturais de referência para areia, silte, argila e cascalho conforme o material exposto. O gerador anterior já relaciona o material ao relevo, à geologia e à água. As proporções ponderadas pela área somam um. São uma hipótese granulométrica independente da identificação química. A compactação de referência é a fração de volume sólido da camada exposta. A porosidade integrada considera as duas camadas. Os poros ocupados são a massa de água dividida pela capacidade já calculada na hidrologia. A umidade volumétrica é o volume equivalente de água dividido pelo volume dos estratos.

Apenas a calcita identificada nos primeiros 5 mm de calcário exposto compõe uma reserva mineral reativa. Esses mols são descontados da matriz inacessível. O restante do calcário e os feldspatos, por exemplo, não são convertidos em nutrientes livres. A erosão dos materiais granulares altera seus saldos secos. O índice mineral, a calibração textural e a reserva inicial são reconstruídos com o terreno. O bloco 12 preserva os estoques móveis, sólidos disponíveis para dissolução, histórico de entradas e sedimentos. A soma global é verificada antes de publicar e depois de carregar.

## Água e transporte

A dinâmica do solo ocorre no passo hídrico de 10 s. O mesmo par massa e entalpia dos poros recebe a infiltração calculada por permeabilidade. A retenção de referência é a fração dos poros dada por 0,13 + 0,67 argila + 0,42 silte − 0,07 cascalho, limitada entre 0,08 e 0,83. Esses pesos são experimentais. O [NRCS](https://www.nrcs.usda.gov/sites/default/files/2022-10/nrcs142p2_051590.pdf#page=1) descreve a relação entre textura e água disponível. Não foi medida uma curva de retenção para cada rocha.

O excesso sobre a retenção retorna ao reservatório superficial da bacia com escala de uma hora. Cada passo limita essa drenagem ao fluxo permeável e a 20% do líquido. O líquido carrega entalpia e a fração correspondente de solutos, inclusive os íons antigos. Pode voltar a infiltrar ou escoar para outras bacias. A lixiviação é contada na saída dos poros. Não há aquífero profundo.

A área exposta ao ar desconta a inundação. A troca sensível usa 3 W/(m² K) vezes a saturação, com limites de estabilidade. A evaporação depende do déficit de pressão de vapor, da área e da umidade relativa à retenção. O coeficiente é 6 × 10⁻⁹ kg/(Pa m² s), com limite de 10% do líquido por passo e da energia acima da referência do gelo. A transferência usa a mesma entalpia do vapor do módulo hídrico. Os sais permanecem na água residual ou precipitam. A evaporação do solo integra também os totais climáticos.

## Química e domínio de validade

A [autoionização](../engine/chemistry/network.cpp) resolve [H⁺][OH⁻] = Kw e [H⁺] − [OH⁻] = excesso de ácido por litro. Cada par é uma forma de equilíbrio da própria água. A solução analítica evita a subtração de números próximos quando há excesso de base. O pH é −log₁₀[H⁺]. A interpolação de pKw usa 14,95 a 0 °C, 14,00 a 25 °C e 13,26 a 50 °C. Os valores foram arredondados a partir da [referência IAPWS](https://iapws.org/public/documents/5pjeC/Kw-2024.pdf#page=6). A conta usa concentrações ideais, sem correção por atividade. Só há leitura em fase líquida, de 0 a 50 °C e até 0,01 de concentração iônica nos limites molares do modelo. Soluções de solo com carbonato, fosfato, ferro ou formas cuja hidrólise não foi modelada ficam sem pH. Na bancada anterior o caso de água pura passou a ter leitura, e o teste ácido admite a contribuição de Kw.

A calcita usa o par formal Ca²⁺ e CO₃²⁻ em quantidades iguais. O teto ideal é √(10⁻⁸·⁴⁸) mol/L usando a referência a 25 °C da [base PHREEQC do USGS](https://wwwbrr.cr.usgs.gov/projects/GWC_coupled/phreeqc.v1/html/phqc_66.htm). O modelo mantém esse valor constante na faixa admitida e aproxima o equilíbrio com escala de uma hora. Não resolve bicarbonato, complexos nem equilíbrio com CO₂. Os quatro sais de bancada usam equivalentes de fórmula neutra, teto de mobilidade experimental de 0,01 mol/L por sal e escala de 120 s. Quando falta água, o excesso precipita nos poros. As quantidades acompanham o solvente. Os equivalentes transportados para a superfície permanecem ali até novo transporte ou infiltração. Não são adicionados como espécies reativas independentes à rede química. Não há calor de dissolução atribuído a esses novos pares formais.

## Indicadores

A disponibilidade é um subconjunto dos mols dissolvidos nos poros. Um fator de umidade até a retenção é multiplicado por um fator térmico triangular em torno de 20 °C com largura de 25 K para cada lado, uma penalidade 1/(1 + 100 m) pela concentração iônica m e uma faixa de pH centrada em 6,5. Sem pH aplicável a ponderação de acidez é 0,5, identificada como hipótese. O índice agrega N, P, S, K, Ca, Mg e Fe com escala de 0,1 mmol/kg por elemento e pondera a estrutura física por compactação e cascalho. É apenas um exemplo de perfil. A consulta Requirements aceita limites próprios de pH, temperatura, saturação, salinidade e concentrações mínimas. Recusa avaliar adequação sem pH válido. Não existe consumo biológico.

## Erosão e sedimentação

Há cinco estoques de origem para areia, argila, sedimento, solo mineral e cascalho. Só os 2 cm superiores efetivamente presentes podem ser destacados. A remoção em kg usa (0,0002 Q + 0,002 P) sen(θ)/(1 + coesão/20.000), limitada à massa remanescente. Q é água que sai no intervalo, P é chuva recebida em kg e θ é a inclinação média. As taxas são exploratórias, inspiradas nos [fatores de erosão e transporte da EPA](https://www.epa.gov/sites/default/files/2018-10/documents/guidance-management-measures-nonpoint.pdf#page=47). O estoque suspenso segue a fração de líquido transportada pelas ligações já existentes. A deposição tem escala de 300 s ou é imediata ao secar.

Cada classe deve satisfazer removido = suspenso + depositado globalmente. O saldo de volume seco depositado menos removido, dividido pela área, produz uma variação de cota disponível na inspeção. O solo atualizado incorpora essa mudança de composição. A drenagem, a colisão, a capacidade de poros e as normais continuam referenciadas ao terreno original. Reconstruir soleiras e contatos mecanicamente após cada depósito fica pendente. O modelo não simula energia mecânica nem carga térmica dos grãos.

[Medições e testes](etapa13-medicoes.md)
