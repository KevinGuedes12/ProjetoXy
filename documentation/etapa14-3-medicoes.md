# Validação e desempenho · 0.14.3

**147 testes C++ e 15 testes do Godot aprovados.** Os 12 cenários geraram, executaram, salvaram e recarregaram o mundo. A verificação comparou a dimensão, a profundidade, a coluna do último ponto e o tick antes e depois da recarga.

## Custo da profundidade

- Em 4096 × 4096, a média de RAM foi de 775,4 MiB a 100 m e 771,4 MiB a 5000 m. O pico do ciclo subiu de 1439,9 para 1442,9 MiB (1,51 GB decimais). Ambos ficaram abaixo da meta de 3 GB. Os rasters de cobertura e a malha regional ocuparam os mesmos 33.588.232 bytes. A geração passou de 8,97 para 9,96 s nesta rodada.
- Em 1024 × 1024, as cinco profundidades ficaram entre 294,2 e 296,9 MiB de RAM média. O arquivo mediu 5,89 MiB a duas casas decimais em todos os casos. O perfil é reconstruído a partir dos campos compartilhados. Estratos sem alterações não precisam de registros individuais.
- A dimensão horizontal foi o principal fator de custo. De 1024 × 1024 para 4096 × 4096 a 100 m, o Turbo caiu de cerca de 211 mil para 6,8 mil ticks/s. O tempo por dia é uma projeção curta. A carga muda com o estado ambiental.

## Memória e arquivo

Valores em **MiB**. As previsões são os pontos centrais do intervalo inicial de ±35%. O primeiro pico medido vai até a publicação do mundo e os primeiros quadros. O segundo cobre todo o processo, inclusive a recarga com o universo anterior ainda residente. A estimativa de troca é recalculada com esse custo. Cada dimensão abre o registro original da rodada.

| Células | m | RAM prev. | RAM média | Erro | Pico inicial | Pico prev. troca | Pico total | Save prev. | Save real | Erro |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| [256 × 256](etapa14-3/dados/256x256x20.json) | 20 | 263,4 | 340,3 | 22,6% | 290,7 | 287,4 | 364,6 | 0,39 | 0,40 | 2,4% |
| [512 × 512](etapa14-3/dados/512x512x100.json) | 100 | 272,5 | 272,3 | 0,1% | 274,7 | 307,5 | 302,7 | 1,56 | 1,60 | 2,3% |
| [512 × 1024](etapa14-3/dados/512x1024x500.json) | 500 | 282,6 | 279,9 | 1,0% | 278,7 | 330,2 | 318,7 | 3,13 | 2,99 | 4,4% |
| [1024 × 1024](etapa14-3/dados/1024x1024x20.json) | 20 | 302,8 | 294,2 | 2,9% | 295,1 | 375,7 | 351,9 | 6,25 | 5,89 | 6,2% |
| [1024 × 1024](etapa14-3/dados/1024x1024x100.json) | 100 | 302,8 | 294,2 | 2,9% | 294,9 | 375,7 | 347,6 | 6,25 | 5,89 | 6,2% |
| [1024 × 1024](etapa14-3/dados/1024x1024x500.json) | 500 | 302,8 | 296,9 | 2,0% | 295,3 | 375,7 | 347,7 | 6,25 | 5,89 | 6,2% |
| [1024 × 1024](etapa14-3/dados/1024x1024x1000.json) | 1000 | 302,8 | 294,4 | 2,9% | 295,2 | 375,7 | 347,6 | 6,25 | 5,89 | 6,2% |
| [1024 × 1024](etapa14-3/dados/1024x1024x5000.json) | 5000 | 302,8 | 294,8 | 2,7% | 295,4 | 375,7 | 347,7 | 6,25 | 5,89 | 6,2% |
| [2048 × 2048](etapa14-3/dados/2048x2048x100.json) | 100 | 400,2 | 388,8 | 2,9% | 403,5 | 600,4 | 549,6 | 25,01 | 24,77 | 1,0% |
| [2048 × 4096](etapa14-3/dados/2048x4096x1000.json) | 1000 | 530,0 | 513,5 | 3,2% | 579,0 | 900,0 | 856,8 | 50,02 | 50,61 | 1,2% |
| [4096 × 4096](etapa14-3/dados/4096x4096x100.json) | 100 | 789,6 | 775,4 | 1,8% | 904,4 | 1499,2 | 1439,9 | 100,03 | 103,41 | 3,3% |
| [4096 × 4096](etapa14-3/dados/4096x4096x5000.json) | 5000 | 789,6 | 771,4 | 2,4% | 904,6 | 1499,2 | 1442,9 | 100,03 | 103,41 | 3,3% |

**Erro percentual absoluto médio** de 4,0% para RAM, 7,3% para o pico de troca, 4,1% para arquivo e 23,0% para geração. Cada erro é a distância entre previsão e medição dividida pelo valor medido. A maior diferença de RAM foi 22,6% no mundo de 256 × 256. Nesse tamanho, o custo do motor, do driver e da renderização detalhada é grande em relação ao terreno. A margem de RAM cobriu 12 de 12 casos. A margem de geração cobriu 12 de 12.

## Tempo e ritmo

Durações em segundos e taxas em ticks/s. A escala inicial de 60 s/s a 1× pede 3600 ticks/s. Um dia tem 5.184.000 ticks. Dividimos esse total pela taxa observada em cada modo.

| Células | m | Gerar prev. | Gerar real | Salvar | Reabrir | 1× | Turbo | Dia a 1× | Dia Turbo |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 256 × 256 | 20 | 0,05 | 0,04 | 0,03 | 0,04 | 3604 | 1145201 | 23m 58s | 5s |
| 512 × 512 | 100 | 0,15 | 0,13 | 0,06 | 0,08 | 3588 | 425250 | 24m 05s | 12s |
| 512 × 1024 | 500 | 0,30 | 0,22 | 0,11 | 0,14 | 3604 | 312256 | 23m 58s | 17s |
| 1024 × 1024 | 20 | 0,58 | 0,43 | 0,17 | 0,23 | 3588 | 204239 | 24m 05s | 25s |
| 1024 × 1024 | 100 | 0,58 | 0,48 | 0,19 | 0,26 | 3587 | 211424 | 24m 05s | 25s |
| 1024 × 1024 | 500 | 0,58 | 0,42 | 0,17 | 0,24 | 3603 | 227561 | 23m 59s | 23s |
| 1024 × 1024 | 1000 | 0,58 | 0,42 | 0,17 | 0,23 | 3607 | 224388 | 23m 57s | 23s |
| 1024 × 1024 | 5000 | 0,58 | 0,46 | 0,15 | 0,24 | 3604 | 233744 | 23m 58s | 22s |
| 2048 × 2048 | 100 | 2,28 | 1,80 | 0,68 | 1,07 | 3590 | 41044 | 24m 04s | 2m 06s |
| 2048 × 4096 | 1000 | 4,54 | 4,25 | 1,46 | 2,26 | 3589 | 17408 | 24m 05s | 4m 58s |
| 4096 × 4096 | 100 | 9,07 | 8,97 | 2,88 | 4,60 | 3591 | 6759 | 24m 03s | 12m 47s |
| 4096 × 4096 | 5000 | 9,07 | 9,96 | 2,74 | 4,65 | 3599 | 6781 | 24m 00s | 12m 45s |

## Método e limites

Windows, Intel Core i5-1235U, 10 núcleos e 12 threads disponíveis, 11,7 GiB de RAM física utilizável, Iris Xe integrada. Godot 4.8, OpenGL, limite de 90 FPS. Seed **425729344589**, grade de 10 m, chunks de 32, Zstandard nível 3. Uma janela oculta por execução com o mapa enquadrado e histórico pessoal desligado. O ensaio inicia com o mapa visível e o suspende no Turbo. O controlador coleta o conjunto de trabalho do processo a cada quadro durante 3 s após 0,5 s de aquecimento. O pico é o máximo do processo informado pelo Windows. O tempo de criação inclui a preparação da simulação e exclui a gravação inicial. O salvamento vem depois das duas janelas temporais, sem miniatura.

Uma rodada inicial orientou o ajuste do custo base e dos coeficientes. A tabela contém a segunda rodada nos mesmos cenários e hardware. Isso limita a generalização para outras máquinas, seeds, níveis de zoom e estados avançados. Uma execução por combinação não permite atribuir pequenas diferenças de velocidade à profundidade. O mapa mínimo, o limite de seed, os chunks parciais, a calibração, a migração 1402, a continuidade entre diferentes divisões da grade e a conservação por material também têm verificações próprias. O Godot em modo sem janela registrou um aviso sobre o repositório de certificados do Windows, já presente na versão anterior. Nenhum teste depende da rede.

[Repetir a matriz no PowerShell](../tests/worlds_benchmark.ps1) · [Coleta no Godot](../tests/worlds_benchmark.gd) · [Testes C++](../tests/worlds_tests.cpp) · [Teste de interface](../tests/creation_smoke.gd) · [Arquitetura e limitações](etapa14-3.md)

## Capturas

![Nova tela de criação](etapa14-3/criacao.png)

![Dimensões independentes e profundidade de 5000 m](etapa14-3/retangular.png)

![Perfil vertical completo](etapa14-3/perfil.png)

![Sonda a 65 m com zoom de 32 vezes](etapa14-3/perfil-zoom.png)
