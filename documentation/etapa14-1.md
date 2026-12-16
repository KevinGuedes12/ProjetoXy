# Projeto XY · 0.14.1

## Barra de navegação

![Mapa natural com os controles recolhidos](etapa14-1/barra.png)

Clique num ícone para abrir o painel acima da barra e clique de novo para fechá-lo. Passe o ponteiro sobre um ícone para ler a descrição. Da esquerda para a direita ficam universo, mapas, célula, estatísticas, laboratórios, ar, água, clima, solo, biomas, habitabilidade, desempenho, configurações e pausa. As categorias ambientais têm atalhos para mapas e laboratórios. O painel de estatísticas contém as abas de geografia, totais, coluna de materiais e térmica. As abas do laboratório podem ser percorridas pelas setas. A roda sobre o mapa controla o zoom. A seleção da célula continua disponível enquanto o laboratório estiver aberto.

A [barra](../game/scripts/world_dock.gd) contém o catálogo de ícones, grupos de mapas e atalhos. Reutiliza as cenas e referências existentes, com um painel aberto por vez. O tamanho considera a área disponível. A transição de abertura dura 130 ms. A [vista](../game/scripts/world_view.gd) mantém o desenho e a luz do mundo ativos mesmo com os painéis recolhidos. A atualização periódica de inspeção, estatísticas e laboratório depende da visibilidade. As configurações de FPS continuam com as opções ilimitado, 30, 60 e 120.

[Mapas](etapa14-1/maps.png) · [Universo](etapa14-1/world.png) · [Laboratório](etapa14-1/lab.png) · [Pausa](etapa14-1/pausa.png)

## Relógio e persistência

Novos universos e restaurações entram em pausa. **Espaço** alterna execução e pausa fora dos campos de texto. Os botões de velocidade ajustam a taxa solicitada, inclusive durante a pausa. O mostrador conta dias e tempo transcorrido desde o tick zero. A hora solar está no painel Universo e depende da época astronômica. O valor real divide ticks concluídos por 60 e pela duração observada, em janelas de pelo menos 0,5 s. O primeiro intervalo após uma mudança precisa ser medido. A taxa antiga 5× permanece no laboratório para compatibilidade.

O [controlador em tempo real](../engine/simulation/realtime.cpp) usa o relógio monotônico, passo de 1/60 s e lotes de até 64 ticks nos universos novos. A frequência dos sistemas continua determinada pelo scheduler. O limite de admissão equivale a dez segundos simulados, 600 ticks a 60 Hz. Quando falta capacidade, somente o intervalo suportado entra no acumulador. O restante do tempo de parede é contabilizado como limitação. Nenhum tick pendente é removido e a fração de tick é preservada. O mundo avança mais devagar sob sobrecarga. A pausa mantém o saldo já aceito. O avanço explícito de ensaios científicos continua recebendo todo o intervalo solicitado.

Um estado de apresentação publicado após lotes completos separa relógio, Sol, biomas e níveis de água da thread física. O desenho aproveita a última versão concluída. A camada de água é solicitada sob demanda. Leituras detalhadas, comandos e salvamentos ainda aguardam uma fronteira física consistente. Comandos aguardando atendimento têm precedência sobre o próximo lote. O painel de desempenho exibe a fila e o tempo limitado desde a abertura do universo.

**Esc** e o menu da barra preservam o estado anterior ao pausar. **Continuar** retoma somente uma execução que estava em curso. **Salvar como** cria outro universo com a simulação atual, inclusive mudanças ainda sem revisão. A cópia passa a ser a ativa. O original permanece no catálogo. **Salvar e sair** e **Salvar e voltar ao menu inicial** aguardam a validação da estrutura, a gravação Zstandard, a releitura dos quadros e do checksum e a publicação no SQLite. Um erro cancela a saída e mantém o mundo e a mensagem acessíveis. **Sair sem salvar** exige confirmação. Consulte a [persistência](persistencia.md) para versões e recuperação.

## Água, ar e clima

A pressão, a composição molar e a pressão parcial de N₂, O₂, Ar, CO₂ e vapor são as das colunas atmosféricas. A mistura simultânea por faces usa subpassos de até 5 s. O gradiente normalizado limitado a um e a difusão limitam a saída de massa por face a 5/120 + 5/1.800 da massa comum. Quatro faces retiram no máximo cerca de 17,8% no mesmo subpasso. As trocas de gás transportam energia. Condensado, gelo, solução e água dos poros continuam no inventário existente.

O [nível de cada bacia](../engine/environment/water.cpp) alimenta o desenho do mapa natural com e sem vegetação, incluindo o cálculo das margens e a profundidade local. A arte detalhada clareia a água majoritariamente congelada. No primeiro instante, preserva-se a lâmina original se o estoque ainda é o da geração. Uma área alagada oculta as árvores imediatamente na atualização visual. A camada é derivada, sem massa própria. Os mapas identificados como iniciais e o relevo original continuam disponíveis para comparação. As aberturas estreitas podem desaparecer na amostragem reduzida. Durante a troca de texturas, um trecho pode mostrar o último estado publicado.

A classificação potencial muda lentamente. A [janela por bacia](../engine/environment/biomes.cpp) registra os níveis mínimo e máximo de 28 amostras de seis em seis horas. A cada semana, a cota aceita se move para o ponto mais próximo dentro desse intervalo. Assim, uma elevação só fica submersa na classificação se a mínima ultrapassar essa cota. A regra inversa usa a máxima para confirmar secagem. Um período que atravessa duas janelas pode exigir uma segunda semana para ser reconhecido. Em paralelo, o habitat de cada coluna exige 28 avaliações consecutivas da mesma candidata. As 15 classes e a arte procedural permanecem potenciais. Não se atribui massa, albedo nem consumo de recursos à vegetação.

A aridez observada agora é a fração E/(E+P) com evaporação E e chuva P na janela. E=P=0 dá **sem fluxo**. Uma janela vazia indica **sem observações**. Ambos ficam em cinza. Chuva medida igual a zero com evaporação positiva resulta em 1. A chuva acumulada e o saldo radiativo também ficam sem cor quantitativa antes da primeira medição. A temperatura e a umidade iniciais continuam identificadas como estimativas ou leituras atuais. A consolidação aos 360 dias é uma convenção do modelo. O histórico usa até doze intervalos de 30 dias completos e o corrente.

[Água](etapa14-1/mapa-water.png) · [Saldo radiativo](etapa14-1/mapa-climate.png) · [Solo](etapa14-1/mapa-soil.png) · [Biomas](etapa14-1/mapa-biome.png)

## Solo e química

O [inventário](../engine/environment/soil.cpp) conserva os dez elementos rastreados por meio de equivalentes de fórmula. As frações desconhecidas seguem sem atribuição. A água contribui com H e O identificados à parte. A rocha mantém as proporções do catálogo. Não há fonte mineral identificada de N, P ou S nesse catálogo. N₂ atmosférico não é registrado como nitrato. Os ensaios de distribuição não receberam sais.

Além da calcita superficial, a fração identificada de feldspato potássico KAlSi₃O₈ em granito e de diopsídio CaMgSi₂O₆ em basalto nos primeiros 1 mm expostos constitui uma reserva de intemperismo. A matriz fixa exclui essa reserva. O solvente mobiliza lentamente equivalentes inteiros, com teto experimental de 10⁻⁵ mol/L e escalas de 90 e 30 dias, respectivamente. Estas constantes representam cenários exploratórios. O cálculo retém os equivalentes de Al e Si na fórmula sem declarar sua especiação. O balanço global compara sólidos, fração dissolvida e material móvel com a reserva e as entradas registradas. A cinética não representa uma taxa geológica calibrada.

A retenção hídrica usa textura, saturação, porosidade e a permeabilidade dos materiais. Na drenagem dos poros, o fator 1/(1+3 f) reduz a mobilidade dos pares formais, com f igual à fração de argila. O nitrato de potássio permanece móvel. O modelo retarda a unidade neutra inteira e mantém o restante no solo. Essa aproximação não resolve troca catiônica seletiva. Os sedimentos registrados alteram a cota hidráulica de cada bacia pelo volume líquido depositado dividido pela área. A soleira compartilhada acompanha o maior deslocamento das duas margens. O deslocamento uniforme mantém a profundidade relativa interna, as ligações originais e as colisões. Não há reconstrução de canais nem de poros.

### pH e disponibilidade

O equilíbrio de água usa o mesmo Kw dependente de temperatura. Para soluções diluídas fechadas de carbonato, fosfato e sulfato, uma busca em escala logarítmica resolve o balanço de carga incluindo prótons ligados, com as referências CO₃²⁻, H₂PO₄⁻ e SO₄²⁻. Os logaritmos das constantes cumulativas a 25 °C seguem a [base PHREEQC do USGS](https://raw.githubusercontent.com/usgs-coupled/phreeqc3/master/database/phreeqc.dat). A aproximação para esses pares restringe a leitura a 15–35 °C, até 0,01 de concentração iônica na escala diluída do modelo e pH de 2 a 12. Atividades, troca externa de CO₂, complexação, hidrólise de ferro e especiação dos silicatos permanecem fora do modelo. A solubilidade formal da calcita continua simplificada. Uma solução com espécies sem suporte fica sem pH. A consulta de adequação preserva o estado indeterminado quando faltam dados e nenhum requisito conhecido falhou.

## Habitabilidade

O [núcleo de consulta](../engine/environment/habitat.hpp) separa a coleta das evidências da avaliação por perfil. A classificação é regional. Uma célula seca pode pertencer a uma região com água em outro ponto. Cada perfil pode definir limites próprios para líquido, temperatura, pressão, umidade, gases, irradiância, nutrientes, salinidade, pH, tempo de observação e amplitude térmica. A evidência inclui o saldo radiativo observado. As máscaras de falha e dados insuficientes são independentes. Uma falha comprovada prevalece. Sem falhas e com algum requisito indeterminado, o resultado é **dados insuficientes**. Os demais são **compatíveis** com o perfil escolhido.

| Perfil | Critérios de ensaio |
|---|---|
| Físico | Água líquida superficial e dos poros ≥ 0,01 kg/m², superfície de 273,15 a 323,15 K, pressão de 50 a 150 kPa, umidade relativa de 5 a 120%, irradiância transmitida de 0 a 1.500 W/m², pressão parcial de N₂ e O₂ ≥ 1.000 Pa cada, CO₂ e vapor ≥ 1 Pa cada |
| Solo e nutrientes | Critérios físicos mais pH de 5 a 8,5, concentração iônica ≤ 0,01 mol/kg na água dos poros, um dia observado, amplitude do ar ≤ 40 K e pelo menos 10⁻⁹ mol/m² potencialmente acessíveis de cada um de N, P, S, K, Ca, Mg e Fe |

Os limites são parâmetros de teste, sem pretensão de definir necessidades universais. O perfil físico permite a noite. A luz transmitida é estimada pelo feixe e pela transmissão atual, com a geometria horizontal antes da primeira amostra. A estabilidade usa os extremos regionais do ar e a duração observada. A disponibilidade é uma parcela da solução dos poros, com os fatores de umidade, temperatura, salinidade e pH da etapa anterior. O pH indeterminado mantém o diagnóstico químico pendente mesmo quando há um índice parcial de fertilidade.

[Resultados por seed, desempenho e limitações](etapa14-1-medicoes.md)
