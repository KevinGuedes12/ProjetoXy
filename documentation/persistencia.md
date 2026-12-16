# Persistência de universos · Etapa 07

## Dependências e execução

SQLite **3.53.4** (port 2) e Zstandard **1.5.7** são bibliotecas estáticas locais do manifesto vcpkg. O triplet alvo e host é x64-mingw-static. O CMake usa unofficial::sqlite3::sqlite3 e zstd::libzstd no núcleo. O comando abaixo usa o terminal configurado por .tools\ambiente.cmd. [Port SQLite](https://vcpkg.io/en/package/sqlite3.html) · [MinGW no vcpkg](https://learn.microsoft.com/en-us/vcpkg/users/platforms/mingw)

    cmd /k .tools\ambiente.cmd
    vcpkg install --triplet=x64-mingw-static --host-triplet=x64-mingw-static --x-install-root=.tools\vcpkg\installed
    cmake --preset release
    cmake --build --preset release
    "%GODOT_EXE%" --headless --editor --import --path "%CD%\game"
    "%GODOT_EXE%" --path "%CD%\game"

O menu inicial lista universos, permite continuar o último utilizado e cria um novo universo após **Gerar e salvar**. A seed pode ser decimal ou aleatória. **Esc** abre o menu da simulação, com salvamento manual, backup e controles de encerramento. A interface pede uma decisão ao sair com alterações pendentes. Um salvamento em andamento mantém a saída bloqueada até concluir. O argumento opcional **-- --storage-dir** aceita um caminho absoluto alternativo.

## Fonte de verdade e estrutura

O C++ é proprietário do estado ativo. Cada revisão binária validada representa o estado persistido. O SQLite indexa revisões, configurações e metadados. O Godot mantém controles, câmera, texturas e gráficos transitórios. Estatísticas reconstruíveis, imagens de mapa e medidas de tempo real são caches ou diagnósticos da sessão.

No Windows, o padrão deriva de **user://universos** do Godot, normalmente **%APPDATA%\Godot\app_userdata\Projeto XY\universos**. O esquema físico é:

    universos/
      xy_worlds.db
      worlds/<id-numérico>/
        thumbnail.png
        saves/<revisão>-<nonce>.xyworld
        backups/<revisão>-<nonce>.xyworld

| Tabela | Campos e papel |
|---|---|
| worlds | ID autoincremental, nome, descrição, seed, datas UTC, última execução, ticks salvos, versões, revisão corrente, miniatura, status e modo de mapa. |
| world_saves | ID, universo, número crescente por universo, espécie, data UTC, ticks, segundos, caminho, estado de validação, tamanhos, checksum e métricas. |
| settings | Uma linha global com autosave habilitado, intervalo, retenção, compressão e último universo. O mapa pertence às preferências de cada universo. |

Seeds, ticks e checksums de 64 bits sem sinal usam texto decimal canônico no banco. IDs administrativos usam inteiro positivo assinado. Consultas com entrada de usuário usam parâmetros. O esquema usa a versão SQLite em **PRAGMA user_version**, migração em transação, chaves estrangeiras por conexão, índice de retenção, journal rollback **DELETE** e **synchronous=FULL**. Feche o jogo antes de copiar a árvore de dados. [Atomic Commit no SQLite](https://sqlite.org/atomiccommit.html)

## Formato binário v1

A assinatura de 8 bytes é **XYWORLD** seguida do byte hexadecimal **1A**. Em seguida vêm versão de 32 bits e marcador **0x01020304**, little-endian. O bloco inicial contém IDs, seed, configuração, dimensões, escala, tempo simulado, seed visual e versões do motor, gerador, configuração, estratos, catálogo e regras físicas. A sequência tem seis blocos lógicos ordenados na versão 0.7, sete na versão 0.8, oito na versão 0.9, nove na 0.10 e dez na 0.11. As versões seguintes acrescentam um bloco por etapa. Cada um termina com um quadro de comprimento zero.

| ID | Conteúdo |
|---:|---|
| 1 | Identidade, configuração, seeds, tempo e versões. |
| 2 | Altitude em ordem de chunks, inclinação, geologia, materiais superficiais, cobertura, estado hidrográfico e amostras ambientais. |
| 3 | Passo fixo, modo, velocidade, ticks, créditos pendentes, resto fracionário, período térmico, alvo de execução e constantes físicas. |
| 4 | Corpos, IDs, contador de IDs, forças pendentes, contato, trabalho e dissipação. |
| 5 | Regiões ativas, ligações, condições de contorno, reservatórios, potência, entalpia e balanços térmicos. |
| 6 | Balanços mecânicos arquivados e diário limitado de eventos de matéria. |
| 7 | Desde a versão 0.8, catálogo e regras químicas, reservatórios, estoques, energia, reações e entradas e saídas. |
| 8 | Desde a versão 0.9, modelo solar, parâmetros, época, último tick integrado, contadores e correções numéricas das superfícies. |
| 9 | Desde 0.10, geometria das colunas, gases, entalpias, fluxos e histórico de contato. |
| 10 | Desde 0.11, massas e entalpias superficiais, solo, condensado, vazões, solutos, contadores e último tick hídrico. |
| 11 | Desde 0.12, estado radiativo, superfície regional, trocas em andamento e janelas observadas. |
| 12 | Desde 0.13, reservas, equivalentes dissolvidos, entradas, sedimentos e totais de transferência. |
| 13 | Desde 0.14, parâmetros ambientais aceitos, classes atual e candidata, contagem de persistência, revisões e último tick por sistema. A arte é reconstruída a partir desses dados, do terreno e da seed visual. |

O cabeçalho de quadro tem 25 bytes. São tipo e versão de 16 bits, índice, tamanho cru e armazenado de 32 bits, método de 8 bits e checksum de 64 bits. Método 1 indica Zstandard e 0 indica conteúdo cru quando a compressão aumenta o tamanho. O nível padrão é 3. Cada quadro tem até 2 MiB descomprimidos. O checksum de quadro cobre o conteúdo cru. O SQLite guarda o checksum de todo o arquivo. O algoritmo FNV-1a de 64 bits detecta corrupção acidental. Autenticidade criptográfica fica fora do formato v1. O leitor restringe comprimentos e quantidades, verifica versões, checksums, sequências, referências e faixas do modelo. [Formato Zstandard](https://www.rfc-editor.org/rfc/rfc8878)

Valores IEEE 754 de 32/64 bits usam little-endian. Somas de precisão estendida usam sinal, expoente e quatro grupos explícitos de 32 bits. Um quadro todo zero encerra o arquivo. A leitura v1 requer os blocos esperados para a versão do motor gravada no arquivo. O leitor 0.14.1 reconhece os motores 700, 800, 900, 1000, 1100, 1200, 1300, 1400 e 1401. O motor 1401 lê as duas versões internas dos blocos 12 e 13. A atualização amplia os equivalentes de intemperismo e inclui as janelas de inundação. Na leitura de blocos antigos, as reservas iniciais são descontadas da matriz mineral conhecida e a janela hídrica começa sem votos. A primeira gravação atualizada cria uma revisão própria. Até 1300 inclusive, a estimativa de biomas é calculada com os dados ambientais presentes na leitura, sem atribuir votos passados. Universos anteriores a 1200 começam sem histórico observado. Até 1200 inclusive, o solo é inicializado com a matriz mineral original e o estoque hídrico existente. Para arquivos anteriores a 1000, cria a [atmosfera](atmosfera.md). Para arquivos anteriores a 1100, incorpora o [inventário hídrico](hidrologia.md) da geografia uma única vez. A topologia é reconstruída a partir do terreno salvo. A química começa vazia para 700. Para 700 e 800, preserva os dois níveis sólidos no bloco 5, associa a água superficial existente, inicia os contadores solares no tick carregado e grava uma revisão nova. A rotina de retenção automática preserva arquivos dos motores anteriores. [Migração e parâmetros solares](astronomia.md#persistência) [Persistência da química](quimica.md#persistência-e-reprodução)

O carregamento restaura as camadas físicas diretamente e reconstrói estatísticas sobre elas. O campo macro deriva dos fluxos do gerador versionado. Os fluxos aleatórios atuais são usados na geração por seed e ID de fluxo. A mecânica e a termodinâmica correntes evoluem deterministicamente entre ticks sem um PRNG mutável. Temperatura e frações da água são derivadas da entalpia. O laboratório volta a listar reservatórios restaurados por ID.

## Publicação, autosave, backups e recuperação

1. O driver monotônico captura o estado mutável sob exclusão mútua na fronteira de tick. O terreno imutável é compartilhado com a tarefa de persistência.
2. Uma transação reserva a posição da revisão. A tarefa escreve quadros e checksums em um temporário no diretório final. O arquivo passa por leitura integral de verificação em buffers pequenos.
3. No Windows, o temporário passa por FlushFileBuffers e por publicação sem sobrescrita via MoveFileExW com MOVEFILE_WRITE_THROUGH. O commit SQLite indexa o novo arquivo e altera o ponteiro corrente.
4. A limpeza exclui apenas revisões automáticas elegíveis e indexadas, depois do commit. A revisão corrente e pelo menos uma revisão anterior verificável ficam protegidas. Backups e salvamentos manuais têm retenção separada da política automática.

Uma interrupção antes do commit pode deixar um arquivo completo órfão ou um temporário. O índice anterior continua apontando para uma revisão utilizável. Um nonce no nome impede sobrescrever o órfão numa nova tentativa. Revisões confirmadas no índice aparecem como disponíveis. Uma interrupção após o commit mantém a publicação nova. A durabilidade física depende do sistema de arquivos, do controlador e do dispositivo. O procedimento foi exercitado no Windows com saída abrupta de processo. [FlushFileBuffers](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-flushfilebuffers) · [MoveFileExW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw)

O autosave ocorre depois de cinco minutos reais por padrão, diante de mudanças nos ticks ou nos comandos da sessão. A retenção padrão é de três revisões automáticas válidas. A interface permite ajustar a periodicidade, a retenção e a compressão. Uma geração, leitura ou gravação em andamento bloqueia um novo autosave no mesmo processo. Compressão e escrita ocorrem fora da thread gráfica. O carregamento constrói o sucessor antes da troca, inicia em pausa e preserva o acumulador que já estava pendente. O tempo de aplicação fechada fica fora do cálculo monotônico.

Se a revisão corrente falhar, abra **Carregar universo → Revisões e backups**. Selecione uma revisão anterior para validar e restaurar. O carregamento bem-sucedido torna a revisão escolhida a corrente. A próxima gravação recebe um novo número. Os arquivos marcados com falha e os órfãos ficam preservados para inspeção. Para uma recuperação manual, feche o jogo e copie a árvore inteira do repositório para outro diretório antes de qualquer intervenção. A reconstrução de um índice perdido e a incorporação de órfãos ficam para uma futura ferramenta de manutenção.

**Duplicar** regrava a revisão com identidade própria e arquivos separados. **Excluir da lista** exige confirmação e arquiva o universo no índice, mantendo os arquivos. Miniaturas usam o raster de altitude do mapa. Uma miniatura ausente ou defeituosa pode ser omitida enquanto a revisão continua utilizável.
