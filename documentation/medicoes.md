# Validação e medições da Etapa 02

Dados coletados em 10 de dezembro de 2026 no Windows 11 x64, com Intel Core i5-1235U, GCC 15.2.0 e Intel Iris Xe. Os testes e benchmarks do núcleo usaram o preset `core-release`. A integração usou o preset `release` e o Godot 4.8 estável.

## Testes

- **15 de 15 casos GoogleTest passaram** com o núcleo compilado independentemente do Godot. A suíte cobre validação de configuração, bordas, chunks parciais, conversões, faixa de seeds, determinismo, ordem de geração, equivalência com amostra direta, limites de altitude e regeneração.
- **O teste headless e o teste gráfico do Godot passaram**. O teste carrega a cena real, usa a classe registrada pela DLL, transfere e confere um chunk parcial, verifica a seed máxima de 64 bits, aciona a rolagem e o botão de regeneração, confere a câmera e valida a seleção de altitude.

## Benchmarks do núcleo

Google Benchmark 1.9.5, em Release, com tempo de parede por operação. Cada medição de mundo completo usa três iterações e inclui alocação, preenchimento e liberação. O lote gera 128 chunks em um buffer reutilizado. As medições de leitura usam o terreno já gerado.

| Mundo em células | Um chunk, µs | Lote de 128, ms | Mundo completo, ms | Milhões de células/s no mundo | Consulta de altitude, ns | Conversões, ns | Leitura no chunk, ns | Terreno, MiB |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 512 × 512 | 94,04 | 12,40 | 23,93 | 10,95 | 27,0 | 26,7 | 4,12 | 1 |
| 1.024 × 1.024 | 91,08 | 12,20 | 89,10 | 11,77 | 28,1 | 27,2 | 4,10 | 4 |
| 2.048 × 2.048 | 88,03 | 11,90 | 330,89 | 12,68 | 28,3 | 27,6 | 4,48 | 16 |
| 4.096 × 4.096 | 86,42 | 11,60 | 1.198,28 | 14,00 | 26,6 | 26,3 | 4,55 | 64 |

As conversões medem uma ida de célula a posição física e um retorno via célula global, chunk e posição local. Os tempos são uma medição local do protótipo. O arquivo `build/terrain-benchmark.json` contém os 24 resultados e o contexto de execução.

## Exploração e memória do jogo

O teste gráfico iniciou a cena em 1.152 × 768 no Compatibility Renderer com OpenGL 3.3, seed inicial `425729344589`, sincronização vertical desativada e limite configurado de 120 FPS. Após estabilizar o HUD, navegou no zoom 8× por 300 quadros. Foram medidos **120,8 FPS** em **2,484 s**, com intervalo máximo de **8,72 ms** e 20 chunks detalhados ao fim do percurso. O limite configurado condiciona a leitura de FPS.

| Fase | Geração medida no núcleo | Memória residente média | Máximo de memória privada amostrada |
|---|---:|---:|---:|
| Exploração | — | 327,40 MiB | 252,52 MiB |
| Regeneração 1 | 2.095,20 ms | 391,21 MiB | 316,62 MiB |
| Após regeneração 1 | — | 328,51 MiB | 252,68 MiB |
| Regeneração 2 | 1.896,15 ms | 392,44 MiB | 316,81 MiB |
| Após regeneração 2 | — | 328,30 MiB | 252,47 MiB |
| Regeneração 3 | 2.970,37 ms | 391,62 MiB | 315,92 MiB |
| Após regeneração 3 | — | 311,68 MiB | 251,79 MiB |

O pico de memória residente registrado pelo Windows foi de **392,52 MiB** na execução final. Uma execução anterior de verificação registrou **403,93 MiB**. As duas ficaram abaixo da meta de 3 GB. As medições são do processo Godot, com amostras a cada aproximadamente 60 ms e três regenerações consolidadas. A memória volta ao patamar de exploração após cada troca no ensaio. O valor de **64 MiB** no HUD é a estimativa da camada de altitude armazenada pelo núcleo.

Os dados brutos estão em `build/game-benchmark/process.csv` e `build/game-benchmark/godot.log`. As capturas `visao-geral.png` e `detalhe.png` são geradas na mesma pasta.

## Ocorrências durante a validação

- A combinação de flags para vincular todo o runtime do MinGW estaticamente gerou referências de runtime não resolvidas. A DLL usa `libgcc` e `libstdc++` estáticas e distribui `libwinpthread-1.dll` do compilador já instalado. A validação gráfica abriu o Godot com esse conjunto.
- A importação do editor dentro do ambiente isolado falhou ao acessar recursos do perfil do Windows. A repetição com o perfil normal concluiu a importação e os dois testes do Godot sem elevação administrativa.

## Melhorias sugeridas para outra etapa

- Medir geração em segundo plano com uma indicação de progresso, a partir da pausa síncrona registrada na regeneração.
- Medir um cache visual com margem ao redor da câmera em percursos longos e comparar a latência com o descarte imediato.
- Repetir as medições em sessões prolongadas e validar o determinismo em outros compiladores antes de prometer reprodução entre plataformas.
