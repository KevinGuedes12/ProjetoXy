# Mundos e subsolo · 0.14.3

[Resultados e capturas](etapa14-3-medicoes.md) · [Execução](../README.md)

## Criar e inspecionar

Abra **Criar novo universo**. Os cinco tamanhos vão de 256 a 4096 por eixo. Desmarque **Quadrado** ou use **Personalizado** para editar os dois eixos. A escala é de 10 m por célula. Em **Configurações avançadas**, ajuste a base de 1 a 3600 segundos simulados por segundo real. A velocidade efetiva depende da máquina e da simulação.

A interface consulta o C++ ao editar e a cada dois segundos enquanto visível. Só o botão **Criar universo** inicia a geração. Deixe o ponteiro sobre as linhas para consultar detalhes do cálculo.

Em **Inspeção da célula** ou **Mapas e visualização**, abra **Geologia · Perfil vertical**. Clique e arraste para sondar. Com a coluna inteira visível, a roda move a sonda. Com zoom, a roda percorre o intervalo. Ctrl + roda amplia em torno do ponteiro. Os botões − e + usam a posição da sonda. Clique duas vezes para restaurar. A listagem abaixo detalha inclusive as camadas finas demais para receber rótulo no desenho.

## Configuração

- [WorldConfig](../engine/world/terrain/world.hpp) agrupa nome inicial, seed uint64, grade, escala, relevo, drenagem, profundidade, versões, orçamento do terreno e relógio inicial. O catálogo do repositório mantém o nome atual após renomear ou copiar. A seção temporal do arquivo é a referência do relógio em andamento.
- A interface aceita 1 a 4096 células por eixo, chunks de 32 × 32 e profundidade de 0,01 a 5000 m. A coluna padrão é de 100 m. As bordas têm dimensões próprias. A grade valida os limites antes da alocação, inclusive por divisão antes de multiplicar. O orçamento dos rasters primários é 256 MiB. Cada região térmica detalhada admite até 1024 células.
- A geração, física, mapas e diagnósticos consultam a grade real. A atmosfera agrupa chunks se ultrapassar 65536 colunas. A câmera enquadra o menor fator de ajuste entre os eixos. Para ampliar o limite do gerador em [grid.hpp](../engine/spatial/grid.hpp), será preciso rever índices da drenagem, orçamento, resolução e limite do arquivo descomprimido de 384 MiB.
- O agendador, os ritmos ambientais, Turbo, eventos e tarefas paralelas independem do perfil visual. As propriedades superficiais consultam a cobertura diretamente. O perfil usa um único Control desenhado pelo Godot.

## Modelo geológico

[Strata](../engine/geology/strata.cpp) preserva a cobertura em centímetros e a geologia superficial. Dois fluxos de ruído independentes da geografia produzem controles de dobra e litologia a cada 64 células. A interpolação bilinear usa coordenadas globais. A malha tem dois floats por nó. Os contatos dependem do relevo e dos campos regionais. As primeiras interfaces da rocha ficam entre 25 e 53 m e entre 66 e 96 m. As camadas seguintes têm escalas de centenas a milhares de metros. Cada intervalo termina no máximo no fundo escolhido.

Há até oito intervalos, incluindo a cobertura. A passagem de inventário soma espessuras por material com compensação numérica. A sonda reconstitui os mesmos intervalos por célula. O perfil consulta a composição de referência, densidade seca, porosidade, permeabilidade, calor específico e condutividade do catálogo. A pressão integra o peso seco acima da sonda com gravidade de 9,80665 m/s². A temperatura parte da estimativa ambiental e usa um gradiente regional em torno de 25 K/km. Ambas são aproximações. Poros representam capacidade potencial, sem acrescentar água.

A faixa ativa de solo e drenagem fica limitada aos primeiros 20 m ou à profundidade da coluna se menor. A térmica detalhada continua limitada à cobertura, à rocha superficial e à água. O inventário geológico já inclui a matéria do solo. A disponibilidade química regional representa um subconjunto desse estoque. Os reservatórios hídricos evoluem separadamente. A listagem do perfil mostra a água inicial.

### Contratos e persistência

- Use `column_at` para os contatos, `matter_at` para os inventários, `stratum_at` para uma profundidade e `cover_at` para a superfície. Essas leituras permitem futuras consultas de poros, depósitos, cavidades, raízes, geotermia e tectônica sem criar um volume 3D.
- `set_permeability` registra uma alteração física esparsa nos estratos abaixo do substrato superficial durante a preparação exclusiva do mundo. O mesmo par célula e camada substitui o valor anterior. Há até 65536 entradas por mundo. A alteração não transfere massa. A interface atual é somente de inspeção.
- [SnapshotCodec](../engine/persistence/snapshot.cpp) usa motor 1403, configuração 4 e gerador superficial 2. Mantém blocos Zstandard e catálogo SQLite. A leitura de versões compatíveis até 1402 usa configuração 3 e estratos 1. Reutiliza os rasters gravados, a profundidade original, os estoques e os ticks. As revisões novas preservam o modelo legado. O carregamento não reescreve o arquivo de origem.

## Recursos e calibração local

[ResourceEstimator](../engine/resources/estimator.cpp) calcula extensões, área e volume. Usa a grade, dimensões reais de tipos C++, rasters, malha, grafo, solo, atmosfera, térmica, química, agendador, texturas, buffers e coexistência até a troca de mundo. Aproxima 0,0079 bacia por célula e 2,75 ligações por bacia. O custo base de 260 MiB e o fator de residência de 0,87 são aproximações para o Godot em modo gráfico. O tamanho Zstandard usa uma razão empírica por nível de compressão. A reserva inclui as revisões automáticas configuradas, um backup e espaço temporário. Revisões manuais adicionais acumulam espaço.

[Machine](../engine/resources/machine.cpp) usa APIs locais do Windows para RAM, processador, afinidade, núcleos, DXGI e espaço no volume do repositório. Usa o primeiro adaptador de hardware do DXGI. Considera compartilhada a GPU com até 512 MiB dedicados e mais memória compartilhada que dedicada. Soma uma vez o cache gráfico à RAM compartilhada. O limite compartilhado não aumenta a memória física disponível.

O indicador usa a maior fração entre pico incremental com margem sobre RAM disponível, reserva sobre espaço livre e cache sobre VRAM dedicada quando aplicável. A RAM livre já desconta o mundo residente. O pico total exibido inclui a coexistência.

| Cor | Critério | Comportamento |
|---|---|---|
| Verde | abaixo de 35% | margem confortável |
| Amarelo | 35% a menos de 60% | consumo moderado |
| Laranja | 60% a menos de 85% | alerta de lentidão |
| Vermelho | 85% ou mais | risco de esgotamento |
| Cinza | RAM ou disco desconhecidos | previsão parcial |

Valores inválidos e disco comprovadamente sem espaço bloqueiam a criação. Pressão de memória gera aviso, pois a RAM livre muda durante a execução e pode ocorrer paginação.

[Histórico local](../engine/resources/history.cpp) usa `performance.sqlite` no diretório dos universos, separado do estado físico e sem envio de dados. A integração mede duração, RAM amostrada nas consultas de progresso, tamanho bruto e comprimido, dimensões, profundidade, seed, bacias, atividade e, quando disponíveis, ticks/s e aceleração. Operações sem execução temporal podem ter esses dados nulos. O jogo mantém a última leitura de execução para saves em pausa. Os testes e benchmarks usam pastas próprias e histórico desligado, exceto o ensaio isolado de calibração.

O estimador consulta até 128 registros recentes do mesmo motor e configuração de hardware. O peso diminui com a distância logarítmica em largura, comprimento e profundidade. A mesma seed recebe peso maior. A duração de geração, a RAM e o armazenamento são corrigidos proporcionalmente à área, com limites. A taxa normal exige escala compatível e peso acumulado de pelo menos 1,5. As observações Turbo ficam separadas. A margem inicial de ±35% cai a ±22% após quatro registros próximos. As faixas são heurísticas, sem garantia estatística.

## Limites restantes

Os estratos descrevem formações de referência. Não há simulação de fluxo profundo, cavernas, extração, tectônica, transporte de calor em profundidade nem biologia ativa. As variações minerais seguem o catálogo do material dominante. Os inventários subterrâneos não oferecem recursos à superfície automaticamente. Alterações esparsas cobrem permeabilidade, sem edição volumétrica genérica.

Picos breves podem escapar da amostragem do histórico. A memória de vídeo depende do driver, zoom e cache. O ensaio de referência utiliza o enquadramento geral. O primeiro mundo em uma máquina nova usa coeficientes de referência. Sem as consultas do Windows, a compatibilidade pode permanecer cinza.
