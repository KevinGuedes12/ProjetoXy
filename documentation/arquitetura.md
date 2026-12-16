# Arquitetura da Etapa 02

## Componentes

| Componente | Implementação | Responsabilidade |
|---|---|---|
| XY Engine | `xy_engine`, biblioteca estática C++20 | Validação da configuração, medidas, coordenadas, seeds, geração e armazenamento das altitudes. É a fonte dos dados do mundo. |
| XY Integration | `xy_integration`, DLL GDExtension | Expõe `XYWorld` como um objeto Godot de referência contada. Possui o mundo por RAII, traduz valores e devolve cópias de chunks e uma visão geral de resolução limitada. |
| XY Game | `game/`, projeto Godot | Câmera, entrada, HUD e renderização 2D. Consulta a extensão e possui apenas os recursos visuais. |

Os alvos de testes e benchmarks dependem do XY Engine. O preset `core-release` desativa a configuração da integração e compila o núcleo com as mesmas opções de otimização do jogo. O manifesto identifica as dependências de testes e benchmarks. O build reaproveita o prefixo local preparado com o vcpkg.

## Espaço e armazenamento

A grade usa origem no canto superior esquerdo, com `x` para a direita e `y` para baixo. O domínio de células é `[0, largura) × [0, altura)`, e o domínio físico correspondente é semiaberto em metros. `WorldMetres` representa uma posição global contínua. `CellCoord`, `ChunkCoord` e `LocalCell` distinguem índices globais, índices de chunks e índices internos. As conversões recusam valores fora dos limites e consideram chunks parciais nas bordas.

O núcleo valida a extensão física, o número representável de células, o orçamento de armazenamento e a faixa numérica do gerador antes de alocar terreno. Cada chunk tem origem global e identificador linear `cy * total_de_chunks_x + cx`, estável para uma mesma grade. A posição do chunk no vetor é calculada a partir da altura real da linha de chunks. O vetor guarda blocos contíguos em ordem de chunk e, dentro de cada bloco, em ordem de linha. A leitura de um chunk entrega uma visão somente leitura válida enquanto seu mundo existir.

Cada célula ocupa um `float` de altitude em metros. O terreno padrão contém 16.777.216 valores, com **64 MiB** estimados pela capacidade do vetor. A geração preenche o terreno completo antes de exibi-lo. O orçamento padrão da camada é de 256 MiB e pode ser ajustado em `WorldConfig`.

O espaço do Godot usa uma unidade gráfica por célula. A câmera se move de forma contínua nesse espaço. O HUD converte a posição observada para metros e a seleção de uma célula usa o piso das coordenadas gráficas. Distância e altitude usam metros. O relógio de geração é monotônico, com tempos exibidos em milissegundos. As unidades reservadas para futuros módulos seguem o SI, com segundos, quilogramas, joules, Kelvin, pascais e mols.

## Geração e seeds

1. A integração recebe uma seed decimal e valida toda a faixa de `uint64_t`. A entrada vazia gera uma seed com `std::random_device`.
2. O núcleo usa uma derivação estável e sequências SplitMix64. A seed raiz, o identificador do fluxo de terreno e a versão entram na derivação. A sequência dá ao FastNoiseLite uma seed de 32 bits e dois deslocamentos espaciais que também dependem da seed inteira.
3. O gerador avalia o centro de cada célula em coordenadas globais. OpenSimplex2, combinado com movimento browniano fractal (FBm), produz o sinal. Frequência, oitavas, lacunaridade, ganho, amplitude, escala espacial e limites de altitude são configuráveis em `TerrainConfig`.
4. O sinal é multiplicado pela amplitude, somado ao ponto médio do intervalo de altitude e limitado a esse intervalo. O algoritmo usa a mesma posição global em amostras diretas e no preenchimento de chunks. A divisão em chunks e a ordem de travessia preservam o resultado.
5. A regeneração constrói um mundo completo e o publica com uma troca de ponteiro. Em caso de erro, o mundo anterior continua disponível. A troca pode manter duas camadas de terreno vivas por um breve período.

A versão do projeto é **0.2.0**, a do formato da configuração é **1** e a do algoritmo de terreno é **1**. A biblioteca de ruído foi compilada no GCC com `-fwrapv` para preservar o comportamento aritmético do hash e com contração de ponto flutuante desativada nessa unidade. A igualdade de amostras foi validada no ambiente Windows/MinGW preparado.

## Renderização e diagnóstico

O jogo usa o Compatibility Renderer. É gerada uma visão geral com até 256 amostras no maior eixo. No zoom de detalhe, apenas os chunks que intersectam a câmera recebem texturas de altitude. Um único `CanvasItem` desenha as texturas com filtragem nearest-neighbor. São enviados até dez chunks novos por quadro, com até 96 texturas de detalhe visíveis. As texturas que saem da área visível são liberadas. A visão geral aparece por baixo dos chunks enquanto eles chegam.

O HUD exibe seed, dimensões, duração medida da geração, FPS, posição, altitude da seleção e a quantidade de chunks detalhados. O tamanho do vetor de terreno é uma estimativa, distinta da memória medida para o processo completo.

## Limites e pontos de extensão

- `TerrainGenerator` define o contrato de amostragem e preenchimento. Um algoritmo novo pode manter a mesma grade e receber seu próprio identificador de versão.
- Novas camadas podem usar os IDs dos chunks sem aumentar o custo de cada célula de altitude.
- Fluxos futuros podem ser derivados por identificador e versão sem consumir o estado pseudoaleatório do terreno.
- A construção do mundo é síncrona. O tempo de geração aparece no HUD, e a janela aguarda durante a regeneração. O orçamento e o tempo de cada geração devem orientar uma eventual execução em segundo plano.
- O alvo gráfico validado é Windows x64, Godot 4.8 de precisão simples e MinGW-w64. A DLL carrega o runtime de threads portátil do compilador a partir da pasta `game/bin`. O núcleo pode ser compilado separadamente.
- A paleta é topográfica e provisória. No zoom geral, o mapa usa uma amostra por texel e a transição para o detalhe pode revelar feições antes subamostradas.
- A validação de determinismo cobre a configuração, versão e ambiente testados. A reprodução bit a bit em arquiteturas e compiladores diferentes fica para uma validação própria.
