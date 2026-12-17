# Projeto XY

**Projeto XY 0.15.3** · [Baixar o instalador para Windows x64](https://github.com/KevinGuedes12/ProjetoXy/releases/download/v0.15.3/ProjetoXY-0.15.3-Windows-x64.exe) · [Notas da versão e SHA-256](https://github.com/KevinGuedes12/ProjetoXy/releases/tag/v0.15.3)

Entre no GitHub com uma conta que tenha acesso ao repositório privado. Abra o instalador, clique em **Instalar** e depois em **Abrir Projeto XY**. O pacote inclui o Godot e as bibliotecas de execução. Funciona offline e dispensa privilégios administrativos.

[Instalação e preparação do ambiente de desenvolvimento](documentation/instalacao.md)

## Laboratório celular

Entre em um universo e acesse **Laboratório celular → Rede → Aeróbio → Criar ensaio**. Use **+0,25 s** ou **Iniciar**. Para ver os reagentes limitantes, selecione **Fluxos e limites**.

[Metabolismo e controles](documentation/etapa15-3.md) · [Experimentos, benchmarks e parecer](documentation/etapa15-3/medicoes.md)

**Arquitetura da 0.15.2** · Abra [Abrir-Dev.cmd](Abrir-Dev.cmd), entre em um universo e clique no ícone de dois círculos concêntricos ao lado da molécula. Escolha **Gradiente de Na⁺ e ATP** e use **+0,25 s** para observar um passo. O menu **Esc** salva os ensaios junto com o universo.

[Laboratório celular e modelo físico](documentation/etapa15-2.md) · [Experimentos, desempenho e limites](documentation/etapa15-2/medicoes.md)

**Bancada da 0.15.1** · Execute [Abrir-Dev.cmd](Abrir-Dev.cmd), entre em um universo e abra o ícone de molécula ao lado do frasco. Escolha **Novo ensaio · Glicólise + fermentação** e **Iniciar rede**. O menu **Esc** salva o laboratório junto com o universo.

[Fundação bioquímica](documentation/etapa15-1.md) · [Ensaios e desempenho](documentation/etapa15-1/medicoes.md) · [Catálogo molecular](documentation/etapa15-1/catalogo.tsv)

Na 0.14.4, consulte [ambiente e ciclos](documentation/etapa14-4.md), [experimento anual](documentation/etapa14-4/ano.md), [desempenho](documentation/etapa14-4/medicoes.md) e [mapas](documentation/etapa14-4/galeria.md).

Na **0.14.3**, abra **Criar novo universo**. Selecione um tamanho ou escolha **Personalizado** para editar os dois eixos. A previsão de recursos aparece antes da geração. Os mundos novos começam com **100 m** de profundidade e aceitam até **5000 m**. Os arquivos antigos conservam a profundidade gravada.

Clique no mapa e abra **Inspeção da célula → Geologia · Perfil vertical**. A roda percorre o perfil, **Ctrl + roda** amplia e o clique posiciona a sonda.

[Arquitetura e limites da 0.14.3](documentation/etapa14-3.md) · [Medições e capturas](documentation/etapa14-3-medicoes.md)

A versão **0.14.2** começa em pausa. A escala inicial é de **60 segundos simulados por segundo real** em 1×. Em **Universo**, ajuste a escala base. **Turbo** suspende o mapa e procura a maior velocidade disponível. Use **Até a data** para parar em um instante específico do universo ou **Voltar ao mapa** para sair do Turbo.

[Escala, hidrologia e execução sem Godot](documentation/etapa14-2.md) · [Validação e desempenho](documentation/etapa14-2-medicoes.md)

Use **Espaço** ou o triângulo na barra inferior esquerda. Clique num ícone para abrir ou recolher o painel. O coração abre a **Habitabilidade**, com os perfis **Físico** e **Solo e nutrientes**. **Esc** pausa e abre as opções de salvamento e saída.

[Interface e ambiente 0.14.1](documentation/etapa14-1.md) · [Relatório e desempenho](documentation/etapa14-1-medicoes.md)

A versão **0.14.0** acrescenta clima observado, inventários de solo e biomas potenciais. No **Mapa natural**, aproxime com a roda do mouse para ver a vegetação em pixel art. O botão **Vegetação** mostra ou oculta a cobertura potencial. Selecione **Biomas potenciais** e clique em uma célula para consultar a estimativa. A vegetação é apenas visual.

[Clima](documentation/clima.md) · [Medições 0.12](documentation/etapa12-medicoes.md) · [Solo](documentation/solo.md) · [Medições 0.13](documentation/etapa13-medicoes.md) · [Biomas e galeria](documentation/biomas.md) · [Medições 0.14](documentation/etapa14-medicoes.md)

A versão 0.11.0 integrou atmosfera regional, hidrologia dinâmica, trocas de calor e transporte de solutos ao relógio do universo. Em **Laboratório**, as abas **Ar** e **Água** permitem intervir na simulação. O seletor de mapas traz os diagnósticos atmosféricos e hídricos. As leituras marcadas como iniciais mantêm a referência da geração.

[Atmosfera](documentation/atmosfera.md) · [Medições 0.10](documentation/etapa10-medicoes.md) · [Hidrologia](documentation/hidrologia.md) · [Medições 0.11](documentation/etapa11-medicoes.md)

A versão 0.9 introduziu calendário solar, radiação, diagnóstico de superfícies e laboratório solar. A Etapa 08 acrescentou um laboratório químico, um catálogo de 118 elementos, composições de materiais e reações de bancada com salvamento. O cenário de referência tem 4.096 × 4.096 células de 10 × 10 m, distribuídas em 16.384 chunks de 32 × 32 células. A área é de 1.677,7216 km². A geografia usa o gerador **2** e os estratos novos usam o gerador **2**.

No menu inicial, escolha **Criar novo universo** ou **Continuar universo**. Dentro do mundo, use **Esc** para salvar, criar um backup, abrir configurações ou retornar ao menu. [Instalação e arquitetura da persistência](documentation/persistencia.md)

O limite de renderização padrão é **Ilimitado**. Em **Configurações**, também é possível selecionar 30, 60 ou 120 FPS. O relógio físico mantém 60 ticks por segundo simulado em qualquer velocidade.

## Compilar e abrir

Depois de clonar o repositório no Windows x64, execute **Preparar-Dev.cmd** para obter as dependências locais, compilar a extensão e importar o projeto. Execute **Abrir-Dev.cmd** para jogar a partir do código. Consulte os [pré-requisitos e comandos](documentation/instalacao.md) antes do primeiro build.

O build usa o GCC e os pacotes já preparados em `.tools`. O preset consulta o prefixo local do vcpkg com o triplet `x64-mingw-static`. É possível indicar outro prefixo compatível por meio de `XY_VCPKG_PREFIX`. A extensão usa a biblioteca godot-cpp 10.0.0 compilada para a API 4.8 na Etapa 01. [Documentação da GDExtension](https://docs.godotengine.org/en/stable/engine_details/engine_api/gdextension/gdextension_file.html)

Use **WASD**, as setas ou arraste com o botão direito ou central para mover a câmera. A rolagem aproxima o terreno sob o ponteiro. O clique esquerdo seleciona uma célula. **Visão geral** reenquadra o mundo. Para gerar com outra seed, abra **Criar novo universo** no menu.

Abra **Mapas e visualização** para acessar os 58 modos de visualização. Clique numa célula e abra **Inspeção da célula → Geologia · Perfil vertical** para ver o esquema vertical e as quantidades físicas. Em **Geografia, matéria e térmica**, a aba **Inventário** mostra os totais da região contabilizada. A regeneração em segundo plano mantém o mundo anterior navegável até a troca.

A profundidade é medida abaixo da superfície de cada célula. O campo de profundidade da cena também aceita valores entre 0,01 e 5000 m.

## Acompanhar o Sol e comparar materiais

Clique no mapa e abra **Laboratório solar → Região do universo**. Aplique a latitude desejada e, antes do primeiro tick, a hora inicial. Clique em **Ativar região da célula selecionada** e em **Iniciar**. Se o relógio estiver pausado, use **Continuar**. A luz é calculada mesmo em regiões inativas. Só as ativas têm temperatura física. A opção **Escurecer à noite** altera a aparência do mapa natural.

Para ver um dia ou um ano sem esperar pelo relógio, escolha **Prévia isolada · posição solar**, ajuste a orientação e clique em **Configurar amostras → Comparar amostras**. A bancada começa com areia e água. Em **Gráficos da prévia**, alterne entre **24 horas** e **1 ano**. Para observar o ano inteiro com o universo imóvel, deixe o relógio pausado.

[Modelo astronômico e limites físicos](documentation/astronomia.md) · [Validação, desempenho e capturas](documentation/etapa09-medicoes.md)

## Usar o laboratório físico

Abra **Laboratório** após a geração e escolha uma região seca com um clique no mapa. Ajuste a massa, o material, a altura inicial acima do terreno, a velocidade XYZ e a restituição. Clique em **Introduzir corpo**. O painel abre a inspeção e mostra a altura sobre o terreno, as unidades físicas e o contato. Use **Iniciar** ou **Continuar** para observar a queda. Use **Pausar** e **+1 tick** para acompanhá-la passo a passo.

Para testar uma encosta, escolha um ponto inclinado e coloque o corpo a 0 m do solo. Os campos de força em **Experimento** aplicam o vetor indicado durante um tick ao corpo selecionado. Clique nos marcadores para trocar de corpo. **Limpar corpos** remove os corpos experimentais e pausa o relógio. O **Registro** mostra as operações recentes de matéria introduzida externamente. A seleção da velocidade preserva a pausa. Use **Espaço** para retomar o relógio.

## Usar o laboratório térmico

Abra **Laboratório → Térmica**. **Montar condução** põe 1 kg de água a 80 °C em contato com 1 kg de água a 20 °C. Use o relógio para acompanhar a evolução em **Leituras e balanços** ou **Gráficos**. **Gelo a 0 °C** prepara 1 kg de gelo. Com **Aplicar J** e o valor pré-selecionado de 166.750 J, metade derrete a 0 °C. Um valor negativo remove energia. **Definir W** aplica potência a cada passo térmico até ser zerada ou alcançar o limite do domínio.

Para simular o terreno, clique em uma célula e use **Ativar chunk**. Selecione **Temperatura física ativa** ou **Capacidade térmica ativa** no seletor de mapas. **Estatísticas → Térmica** mostra separadamente o terreno ativo, os reservatórios do laboratório e o balanço mecânico. A temperatura do mapa **Temperatura ambiental estimada** vem da geração procedural.

## Usar o laboratório químico

Abra **Laboratório → Química → Bancada**. Crie um reservatório e selecione sua substância e unidade. Use **Adicionar a A** para registrar a entrada de matéria. No seletor **Reação em A**, escolha uma reação, clique em **Ativar reação** e inicie ou retome o relógio. **Leituras e balanços** mostra concentrações, fases da água, pH ideal quando aplicável e os resíduos de conservação. **Gráficos** acompanha o reservatório selecionado e **Catálogos** reúne os elementos e as substâncias.

Para observar a dissolução, adicione 1 kg de H₂O e depois NaCl, selecione **Dissolução de NaCl** e avance o relógio. Observe o aparecimento de Na⁺ e Cl⁻ e a queda de temperatura. Consulte os modelos e seus limites. [Fundamentos da química](documentation/quimica.md)

## Testar

Para compilar e testar o núcleo em Release, sem carregar a extensão ou iniciar o Godot, use o preset independente.

```bat
cmake --preset core-release
cmake --build --preset core-release
ctest --preset core-release
```

Para testar a extensão e a cena, compile e importe conforme a primeira seção e execute os testes no Prompt de Comando da raiz.

```bat
set "GODOT_EXE=%CD%\.tools\godot\Godot_v4.8-stable_win64_console.exe"
"%GODOT_EXE%" --headless --path "%CD%\game" --script "%CD%\tests\creation_smoke.gd"
"%GODOT_EXE%" --headless --path "%CD%\game" --script "%CD%\tests\godot_smoke.gd"
"%GODOT_EXE%" --headless --path "%CD%\game" --script "%CD%\tests\physics_smoke.gd"
"%GODOT_EXE%" --headless --path "%CD%\game" --script "%CD%\tests\thermal_smoke.gd"
"%GODOT_EXE%" --headless --path "%CD%\game" --script "%CD%\tests\persistence_smoke.gd"
"%GODOT_EXE%" --headless --path "%CD%\game" --script "%CD%\tests\chemistry_smoke.gd"
"%GODOT_EXE%" --headless --path "%CD%\game" --script "%CD%\tests\solar_smoke.gd"
"%GODOT_EXE%" --headless --path "%CD%\game" --script "%CD%\tests\air_smoke.gd"
"%GODOT_EXE%" --headless --path "%CD%\game" --script "%CD%\tests\water_smoke.gd"
"%GODOT_EXE%" --headless --path "%CD%\game" --script "%CD%\tests\climate_smoke.gd"
"%GODOT_EXE%" --headless --path "%CD%\game" --script "%CD%\tests\soil_smoke.gd"
"%GODOT_EXE%" --headless --path "%CD%\game" --script "%CD%\tests\biomes_smoke.gd"
"%GODOT_EXE%" --headless --path "%CD%\game" --script "%CD%\tests\dock_smoke.gd"
"%GODOT_EXE%" --headless --path "%CD%\game" --script "%CD%\tests\habitat_smoke.gd"
"%GODOT_EXE%" --headless --path "%CD%\game" --script "%CD%\tests\turbo_smoke.gd"
```

## Medir

No terminal configurado, execute os benchmarks do núcleo isolado. O JSON contém os dados completos da execução.

```bat
build\core-release\xy_benchmarks.exe "--benchmark_filter=GenerateWorld/4096|LookupMaterial|CalculateMass|CalculateVolume|MatterCell" --benchmark_out=build\matter-benchmark.json --benchmark_out_format=json
build\core-release\xy_benchmarks.exe "--benchmark_filter=^Physics" --benchmark_repetitions=3 --benchmark_out=build\physics-benchmark.json --benchmark_out_format=json
build\core-release\xy_benchmarks.exe "--benchmark_filter=^Thermal" --benchmark_repetitions=3 --benchmark_out=build\thermal-benchmark.json --benchmark_out_format=json
build\core-release\xy_benchmarks.exe "--benchmark_filter=^Persistence" --benchmark_out=build\persistence-benchmark.json --benchmark_out_format=json
build\core-release\xy_benchmarks.exe --benchmark_filter=Solar --benchmark_repetitions=3 --benchmark_min_time=0.25s --benchmark_out=build\etapa09-benchmark.json --benchmark_out_format=json
build\core-release\xy_benchmarks.exe "--benchmark_filter=^BM_Chem" --benchmark_repetitions=3 --benchmark_out=build\chemistry-benchmark.json --benchmark_out_format=json
```

Com o jogo compilado e importado, execute a medição gráfica no Windows. Os resultados ficam em `build/matter-game-benchmark/`, `build/physics-game-benchmark/` e `build/thermal-game-benchmark/`, conforme o modo selecionado.

```bat
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests\measure_game.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests\measure_game.ps1 -Physics
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests\measure_game.ps1 -Thermal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests\measure_game.ps1 -Persistence
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests\measure_game.ps1 -Chemistry final
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests\measure_game.ps1 -Solar final
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests\measure_game.ps1 -EnvironmentModel biomes
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests\measure_environment_year.ps1
```

- [Validação e medições da Etapa 08](documentation/etapa08-medicoes.md)
- [Validação, benchmarks e capturas da Etapa 07](documentation/etapa07-medicoes.md)
- [Arquitetura, equações e limites da termodinâmica](documentation/termodinamica.md)
- [Validação e medições da Etapa 06](documentation/etapa06-medicoes.md)
- [Relógio, scheduler e mecânica clássica das etapas 04.4 e 04.5](documentation/mecanica.md)
- [Validação e medições das etapas 04.4 e 04.5](documentation/etapas04-4-04-5-medicoes.md)
- [Catálogo, fórmulas e estrutura vertical da Etapa 04](documentation/materia.md)
- [Testes e medições da Etapa 04](documentation/etapa04-medicoes.md)
- [Arquitetura, parâmetros e decisões da Etapa 03](documentation/geografia.md)
- [Resultados históricos da Etapa 03](documentation/etapa03-medicoes.md)
- [Fundação arquitetural da Etapa 02](documentation/arquitetura.md)
- [Medições históricas da Etapa 02](documentation/medicoes.md)
