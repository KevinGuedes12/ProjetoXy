# Geografia procedural da Etapa 03

Projeto **0.3.0**, formato de configuração **2**, gerador **2**. O mundo jogável conserva a grade de 4.096 × 4.096 células, o passo de 10 m e os chunks de 32 × 32. O núcleo aceita grades menores para ensaios e recusa qualquer eixo acima de 4.096. Coordenadas e distâncias do núcleo usam o espaço global. O Godot usa uma unidade gráfica por célula.

## Ordem de geração e contratos

1. A seed decimal inteira entra como `uint64_t`. A entrada vazia usa a geração automática do sistema. SplitMix64 deriva cada fluxo de um identificador estável e da revisão explícita desse fluxo. Os módulos usam fluxos separados para continentalidade, elevação, cadeias, rugosidade, precipitação de referência, geologia, materiais, ambiente e detalhe gráfico. O FastNoiseLite recebe os 32 bits inferiores da primeira saída do fluxo, reinterpretados como inteiro com sinal. Duas saídas adicionais determinam fases espaciais de 24 bits. A derivação de novos fluxos preserva o estado e o identificador dos anteriores.
2. O gerador monta uma grade bilinear de macroformas com pontos a cada oito células. Cada ponto contém elevação de base, continentalidade, influência montanhosa e intensidade da rugosidade. A elevação de cada célula combina essa base com detalhe local, respeitando o intervalo configurado. O mesmo algoritmo amostra coordenadas diretamente e preenche as linhas dos chunks.
3. A inclinação é calculada em relação aos vizinhos cardinais com diferenças centrais no interior e unilaterais nas fronteiras. Seu valor é `atan(sqrt(dx² + dy²))`. A camada armazena meio grau por unidade. O inspetor combina inclinação, curvatura de vizinhança e altura de transbordamento para distinguir as formas.
4. A hidrografia global lê a elevação como uma entrada imutável. Ela produz tipo hídrico, superfície de transbordamento, direção cardinal e intensidade aproximada da drenagem.
5. A geologia determina um substrato regional. A superfície usa substrato, inclinação, altitude, cobertura mineral estimada, umidade de proximidade e presença de água para escolher um material. A camada ambiental posterior guarda estimativas em escala menor. O motor calcula as estatísticas uma vez por mundo.
6. O Godot recebe pixels de dados em RGBA para as regiões consultadas. Um shader aplica paleta, profundidade visual, textura matemática e iluminação da encosta. As dez visualizações usam os mesmos dados. A visão geral usa até 384 texels por eixo. A intermediária agrega até 4 × 4 células por texel. A próxima usa um texel por célula e até 96 texturas ativas. Os detalhes subcelulares do shader são gráficos.

A aplicação calcula o mundo em uma thread C++ e publica o objeto completo na thread principal. A interface exibe a etapa e sua fração quando disponível. Uma regeneração conserva o mundo anterior durante o processamento. Recursos, câmera e nós permanecem na thread do Godot. [Regras de thread do Godot](https://docs.godotengine.org/en/stable/tutorials/performance/thread_safe_apis.html)

## Parâmetros e efeitos

| Componente | Parâmetros padrão | Efeito |
|---|---|---|
| Continentalidade | OpenSimplex2 FBm com três oitavas, escala de 25,5 km e ganho 0,44. Domínio deformado até 5,4 km por eixo com campos de 17,8 km. Deslocamento derivado da seed de −0,39 a +0,41. | Altera extensão, recorte e posição das massas sem privilegiar o centro ou o perímetro. |
| Elevação regional | Campos de 7,9 km para relevo, 11,5 km para relevo suave e 5,1 km para vales. Peso do fundo marinho 1.080 m e peso continental 570 m. | Combina relevo regional, planícies variáveis e depressões. |
| Cadeias montanhosas | Máscara regional de 16,3 km. Ridged FBm de 6,5 km, quatro oitavas, ganho 0,48, lacunaridade 2,1. Coordenadas rotacionadas pela seed, com fatores de escala 0,50 e 1,55. Influência máxima de 1.970 m. | Agrupa cristas e picos em regiões com transições de altitude. |
| Detalhe local | Frequência 0,009 por 10 m, três oitavas, lacunaridade 2, ganho 0,5 e amplitude máxima 46 m, modulada pela rugosidade. Intervalo final de −1.600 a 2.650 m. | Adiciona variação coerente em escalas de aproximadamente 1,1 km a 278 m. |
| Água | Nível do mar 0 m, quantização de 0,25 m, lagos com pelo menos 80 células e 3 m de profundidade potencial. Aporte relativo de 0 a 14 por célula calculado em blocos de 320 m. Limiar fluvial de 18.500 unidades acumuladas. | Separa oceanos, bacias com água, rios iniciais e drenagem potencial seca. |
| Substrato | Ruídos regionais de 10,3 e 7,3 km, com deformação de escala 12,1 km e amplitude 1,7 km. | Forma manchas contínuas de rocha genérica, granito, basalto, calcário e arenito. |
| Superfície | Variação de espessura em 1,8 km e de granulometria em 820 m. Distância aproximada à água interpolada em uma grade de 160 m. | Favorece exposições de substrato, argila, cascalho, areia, sedimentos ou solo mineral conforme o local. |
| Ambiente | Blocos de 320 m. Temperatura de referência 291 K, gradiente de latitude local de 4 K e queda de 6,5 K/km acima de 0 m, com variação de ruído. Umidade combina aporte e distância da água. Luz usa um campo de 13,6 km e uma correção por umidade. | Fornece estimativas de temperatura, umidade, iluminação e distância aproximada à água. |

Os IDs de material são estáveis. Valores 0–4 identificam rocha genérica, granito, basalto, calcário e arenito, nessa ordem. Valores 5–9 correspondem a argila, cascalho, areia, sedimentos e solo mineral. O catálogo guarda identidade e nome. Composição química e propriedades mecânicas poderão ser adicionadas pelos módulos responsáveis.

## Hidrografia

Os oceanos abrangem células abaixo do nível do mar conectadas por quatro vizinhos às fronteiras submersas. Uma massa interna abaixo do mar é avaliada como bacia. O Priority-Flood percorre a grade inteira a partir das bordas, com filas FIFO por nível de 0,25 m, e produz uma superfície auxiliar de transbordamento. A elevação original permanece acessível também sob a água. [Algoritmo Priority-Flood](https://experts.umn.edu/en/publications/priority-flood-an-optimal-depression-filling-and-watershed-labeli/)

O escoamento escolhe o vizinho de menor nível auxiliar quando há descida. Nas regiões planas, segue o predecessor determinado pelo percurso do flood. A acumulação percorre essa ordem em sentido inverso e soma as contribuições regionais. Um lago candidato exige um conjunto contíguo deprimido, um ponto de saída, área, profundidade e aporte acumulado proporcional à área. Bacias aprovadas recebem uma superfície horizontal de transbordamento. Rios aparecem nos canais com aporte suficiente e com o terreno próximo da cota auxiliar. Um caminho potencial com aporte insuficiente ou que cruza uma depressão seca continua seco.

A profundidade é calculada da superfície menos a altitude do terreno para oceanos e lagos. Nos rios iniciais, a profundidade usa uma função limitada da intensidade acumulada. As redes de drenagem são cardinais. O nível dos lagos é uma estimativa estática. O volume de equilíbrio e o escoamento ao longo do tempo ficam para futuros modelos físicos.

## Camadas e memória

| Camada persistente | Representação | Mundo padrão |
|---|---|---:|
| Elevação | `float` em ordem de chunk | 64 MiB |
| Inclinação | Um byte em meios graus, ordem de linha | 16 MiB |
| Dados hídricos | Nível auxiliar de 16 bits, direção, intensidade e tipo de um byte cada | 80 MiB |
| Geologia | ID de um byte | 16 MiB |
| Material superficial | ID de um byte | 16 MiB |
| Macroformas | Lattice 513 × 513 de quatro floats | 4,02 MiB |
| Ambiente | Grade 128 × 128 de quatro floats | 0,25 MiB |

O total persistente estimado é **196,27 MiB**. O processamento de água usa cerca de **160,50 MiB** adicionais de buffers temporários no mundo padrão, incluindo quantização original, fila encadeada reaproveitada para aporte, vetor topológico reaproveitado para testar lagos e tabelas de níveis. As estatísticas conectadas são calculadas separadamente com um vetor de bits e uma fila de fronteira. A camada visual limita texturas e descarta as que saem da região observada.

## Pontos de extensão e limites

- A topologia pode fornecer cotas e direções de drenagem para futuros módulos de fluidos e erosão. Os tipos atuais de água são condições iniciais.
- A consulta ambiental e os IDs de substrato e superfície dão aos módulos futuros uma base de umidade, iluminação, temperatura, inclinação e proximidade hídrica. Cada novo módulo pode derivar seu próprio fluxo de seed.
- A rede D4 representa curvas por degraus de célula. O mapa técnico de drenagem e a profundidade usam amostras do interior e dos cantos de cada texel reduzido. Canais muito estreitos ficam mais legíveis na visão próxima.
- Os dados ambientais são aproximações espaciais estáticas. A biologia, a geologia dinâmica, processos atmosféricos e volumes de equilíbrio pertencem a etapas futuras.
- A reprodução bit a bit foi validada para a versão e o ambiente Windows/MinGW. Outras plataformas exigem medições próprias.
