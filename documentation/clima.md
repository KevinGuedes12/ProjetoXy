# Clima regional · 0.12.0

> Este documento registra a etapa original. Consulte as [alterações da versão 0.14.1](etapa14-1.md) para os critérios e limites atuais.

Em **Tempo**, a inspeção mostra condições meteorológicas. Em **Clima**, os mapas usam médias ou totais da janela observada. Sem amostras, a temperatura inicial é a estimativa do terreno, a umidade vem do ar e a aridez usa o complemento da umidade estimada. Chuva acumulada começa em zero. A inspeção identifica a origem. A cada 10 s simulados o [módulo climático](../engine/environment/climate.cpp) fecha as trocas do intervalo logo após a água. Temperatura do ar, pressão e umidade vêm das colunas reais. O estoque de gotas da hidrologia determina a fração nublada c = 1 − exp(−m/g), com g igual a 0,16 kg/m² vezes a área da região.

## Radiação e efeito estufa

Adotei uma camada cinza inspirada na [aula de transferência radiativa do WHOI](https://gfd.whoi.edu/wp-content/uploads/sites/18/2018/03/Lecture_1_Emanuel_218144.pdf#page=7) e nas parcelas do [balanço de energia da NASA](https://science.nasa.gov/earth/earth-observatory/climate-and-earths-energy-budget/). Os coeficientes abaixo são hipóteses de simulação. Não são uma calibração do clima da Terra.

Com V e C em kg/m² de vapor e CO₂, a reflexão da camada é 0,48 c, a absorção de onda curta é 0,09 + 0,09 (1 − exp(−V/20)) + 0,05 c. O restante incide na superfície com o albedo do material. A emissividade infravermelha e = 1 − exp(−0,18 − 0,08 √V − 0,13 ln(1+C) − 1,5 c) também determina a fração absorvida no infravermelho.

Para temperatura superficial Ts, do ar Ta e do espaço T₀, o fluxo térmico líquido da superfície é εσ [Ts⁴ − e Ta⁴ − (1−e) T₀⁴]. A parcela εeσ(Ts⁴ − Ta⁴) chega à camada. A janela direta deixa escapar ε(1−e)σ(Ts⁴ − T₀⁴). A atmosfera emite ao espaço eσ(Ta⁴ − T₀⁴). O crédito no ar inclui a absorção solar e exclui a emissão para o espaço. O teste soma as parcelas de forma independente. O saldo no topo é incidente menos refletida menos infravermelho que sai.

A rede ativa resolve a emissão implicitamente com temperatura radiativa equivalente do céu. Sua energia já inclui o retorno do ar. O balanço regional recebe a parte atmosférica dessa mesma operação. A água sem amostra ativa usa a mesma partição, respeitando o limite de troca de películas finas. A área horizontal e o tempo já atendidos são descontados antes de calcular a superfície mineral restante. Esta usa uma capacidade agregada de 0,5 m do material central, com contato sensível de 8 W/(m² K), e conserva seu estado térmico enquanto coberta. Não se soma essa capacidade ao inventário geológico. A temperatura superficial exibida é ponderada pela área e pelo intervalo. O ar recebe o saldo acumulado a cada 10 s. Até lá, as parcelas aguardam no registro regional persistido. O mapa solar legado de absorção mostra a estimativa por albedo de céu livre. O inspetor local inclui a transmissão atual.

## Circulação, tempo e estatísticas

A mistura de ar mantém o passo de 5 s e o cálculo simultâneo de faces. No mundo acoplado, ao gradiente normalizado de pressão da [Etapa 10](atmosfera.md) soma-se 0,15 (T₁−T₂)/max(T₁,T₂). O resultado é dividido por 1 + |Δz|/250 m e limitado a ±1. Trata-se de uma aproximação de diferenças de espessura e de resistência topográfica. O transporte segue com a composição e a entalpia do doador. Em equilíbrio isotérmico e hidrostático o fluxo continua nulo. Não há imposição aleatória de ventos ou chuva. Não são resolvidas convecção vertical, espectros de absorção, rotação planetária nem circulação de grande escala.

As somas ponderadas pelo tempo guardam temperatura média, extremos, umidade, precipitação, evaporação, frequência de superfície abaixo de 273,15 K e disponibilidade de água. Esta última combina saturação dos poros e estoque superficial equivalente a até 50 mm. A frequência de congelamento marca condição térmica, não formação de cristais. O índice de aridez observado é (evaporação + 0,01)/(evaporação + chuva + 0,02) em mm. Mede a partição dos fluxos existentes, sem estimar evapotranspiração potencial.

O bloco 11 guarda até 12 períodos completos de 30 dias e o período em curso, inclusive trocas ainda abertas. A classificação passa a consolidada no modelo após 360 dias observados. A [normal climatológica da OMM](https://community.wmo.int/site/knowledge-hub/programmes-and-initiatives/climate-services/wmo-climatological-normals) usa 30 anos. Aqui o horizonte é curto, apropriado para comparar tendências simuladas. A migração começa a contar no tick carregado. A rotação e o ano do modelo solar continuam determinando os ciclos diários e sazonais.

[Ensaios da Etapa 12](etapa12-medicoes.md)
