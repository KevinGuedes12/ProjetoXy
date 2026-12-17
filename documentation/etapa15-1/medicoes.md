# Etapa 15.1 · Ensaios e escalabilidade

[Guia e referências científicas](../etapa15-1.md) · [Catálogo](catalogo.tsv) · [Vias](reacoes.tsv) · [Execução dos ensaios](experimentos.txt) · [Testes](testes.txt) · [Amostras de desempenho](desempenho.txt)

## Ensaios químicos

Os números abaixo descrevem a simulação. Não são medições experimentais de sistemas vivos. Os [testes de vias](../../tests/biochemistry_tests.cpp) criam um frasco independente de 1 L a 298,15 K e pH 7. Para cada reagente, exceto solvente e tampão, a quantidade inicial é o módulo do coeficiente vezes 1 mmol. São 10 µmol de sítios e um passo de 0,25 s. Produtos inicialmente ausentes usam o piso do logaritmo. A coluna de ATP contabiliza a variação molecular no frasco. Calor positivo indica aquecimento.

| Experimento | Extensão em µmol | ATP em µmol | Calor em J | Resultado |
|---|---:|---:|---:|---|
| Hidrólise de ATP | 66,077 | −66,077 | 1,322 | ADP, Pi e H⁺ |
| Síntese de ATP isolada | 0 | 0 | 0 | Bloqueio por ausência de mecanismo acoplado |
| Glicólise global | 19,823 | +39,646 | 0,833 | 39,646 µmol de piruvato e de NADH |
| Fermentação láctica | 41,667 | 0 | 0,750 | Lactato e NAD⁺ sem O₂ |
| Oxidação do piruvato | 2,895 | +57,904 | 5,330 | Consumo de O₂ e geração de CO₂ |
| Síntese oxidativa via NADH | 9,651 | +38,603 | 3,860 | Quatro ATP por duas moléculas de NADH no modelo |
| Transferência do PEP | 33,038 | +33,038 | 0,595 | PEP e ADP consumidos |
| Acilação agregada | 4,989 | −9,978 | 0,140 | Formação de DPPC |
| Condensação sem ativação | 0 | 0 | 0 | Bloqueada |
| Formação de glicilglicina | 8,333 | −8,333 | 0,100 | Consumo de duas glicinas por ligação |
| Hidrólise de glicilglicina | 26,667 | 0 | 0,213 | Retorno de 53,333 µmol de glicina |
| Ligação fosfodiéster | 8,042 | −8,042 | 0,137 | Geração de pApA e PPi |
| Hidrólise de pApA | 20,000 | 0 | 0,160 | Retorno de 40 µmol de AMP |

No conjunto das 21 regras, os maiores resíduos absolutos observados foram 1,41 × 10⁻¹⁴ mol ou menos por elemento e 5,36 × 10⁻¹² C ou menos em carga. A saída dos passos individuais registrou resíduo térmico de 0 J na precisão impressa. Cada caso exigiu erros de massa e de espécie abaixo de 10⁻¹² kg e 10⁻¹² mol, respectivamente. Os dois casos bloqueados poderiam apresentar ΔG inicial negativo pela regularização de produtos ausentes, mas dependem de ativação. A isomerização, em outro ensaio, foi bloqueada especificamente por ΔG positivo. Após alterar a concentração, a extensão foi limitada no equilíbrio com tolerância de 10⁻⁶ J/mol.

| Hidrólise de ATP com ATP, ADP e Pi a 1 mmol/L | Velocidade inicial em µmol/s |
|---|---:|
| 298,15 K, pH 7,2, 10 µmol de sítios | 266,667 |
| 308,15 K, demais condições mantidas | 462,116 |
| pH 5, demais condições mantidas | 90,962 |
| 20 µmol de sítios, demais condições mantidas | 533,333 |
| Sem catalisador | 0 |

Dobrar os sítios preservou o ΔG inicial e resultou na mesma concentração de ATP após 500 atualizações, dentro de 10⁻¹² mol/L. A rede sem O₂ produziu lactato e ATP. A via aeróbica só liberou CO₂ depois de receber oxigênio no ensaio. A transferência de O₂ da química anterior debitou a origem e conservou calor sensível. O teste térmico trocou 418 J com 1 L, verificou aumento de 0,1 K e rejeitou uma transferência fora de faixa.

## Ambiente, continuidade e interface

- Os [testes hidráulicos](../../tests/water_tests.cpp) comparam encostas com e sem traçador. O estado hídrico natural foi idêntico. A carga experimental mostrou transporte, adsorção, sólido remanescente e degradação de maltose. Em bacias de níveis iguais, a dispersão transferiu glicose sem descarga líquida. Uma barreira acima da superfície impediu a troca.
- Na membrana, com ATP inicialmente à mesma concentração, a tensão de 25 mV transferiu parte do ATP e reduziu o módulo do gradiente. A glicose só atravessou quando ganhou permeabilidade própria.
- A [revisão de 0.14.4](../../tests/fixtures/universe-0.14.4.bin) abriu com laboratório vazio. Em Turbo, uma cópia com rede, membrana e amostra avançou 1.200 ticks, foi salva e recuperada. Após mais 1.200 ticks em cada execução, frascos, conexões, amostras, tempo, calor e estado hídrico coincidiram exatamente. O teste adicional de pH cobre os limites 3 e 11, inclusive 53 mL.
- O [roteiro Godot](../../tests/bio_smoke.gd) verificou o painel, ativação, pausa, velocidade, diagnóstico, reação manual, balanço, amostra, conexão e recuperação pelo menu. O painel foi verificado em 1152×768, 800×600 e 540×480. As capturas mostram [rede](01-rede.png), [balanço](02-balanco.png) e [transporte](03-amostra.png). O instante de pausa das imagens varia com a entrega dos quadros. O teste determinístico usa ticks fixos.

## Desempenho

Windows x64, build Release local, sem renderização no trecho cronometrado. O [benchmark](../../benchmarks/biochemistry.cpp) cria frascos de 1 L com glicose, ADP, Pi e NAD⁺ a 10 mmol/L cada, 295–306 K e pH de 6,6 a 7,5. Cada frasco tem duas vias habilitadas, glicólise e fermentação, com 10 e 4 µmol de sítios. Há uma atualização de aquecimento e 11 cronometradas de 0,25 s simulado. Cada tamanho roda em processo separado. São três séries completas. A duração central é a mediana das três medianas. A memória indica a mediana do pico do conjunto residente do processo e o acréscimo sobre o pico anterior à criação. Alocador e inicialização do catálogo influenciam tamanhos pequenos.

| Frascos ativos | ms por atualização | Faixa das medianas em ms | Pico em MiB | Acréscimo em MiB |
|---:|---:|---:|---:|---:|
| 100 | 0,155 | 0,143–0,173 | 7,07 | 0,22 |
| 1.000 | 1,640 | 1,549–1,765 | 7,80 | 0,95 |
| 10.000 | 17,292 | 16,072–17,686 | 14,97 | 8,10 |
| 100.000 | 156,120 | 140,252–159,056 | 76,66 | 69,82 |

Todos os tamanhos produziram ATP e passaram na auditoria. O tempo central variou entre 1,55 e 1,73 µs por frasco. A 100 mil frascos, quatro atualizações consomem cerca de 0,62 s reais por segundo simulado só nesse núcleo. O limite teórico nessa carga é aproximadamente 1,6× antes de hidrologia, física, interface e persistência. É o teto atual de quantidade de frascos e uma carga inadequada para Turbo rápido. A medição exclui construção, auditoria final, gravação e redes com muitas membranas, amostras ou reações próximas do equilíbrio.

### Controle sem atividade bioquímica

O [mesmo teste de referência](../../benchmarks/bio_idle.cpp) usou mundo 256², semente 425729344589, 432 mil ticks em Turbo, sem laboratório ativo. A 0.14.4 foi medida antes da integração em sete repetições. A 0.15.1 final teve três séries de sete. As medianas por série nova foram 154,516, 146,250 e 134,552 ms.

| Versão | Mediana de tempo em ms | Mediana de RAM residente em MiB | Ticks/s |
|---|---:|---:|---:|
| 0.14.4 | 152,778 | 9,81 | 2.827.640 |
| 0.15.1 | 146,250 | 9,71 | 2.953.840 |

A variação da mediana acumulada foi de −4,3% em duração. A série mais lenta ficou 1,1% acima da referência. Água e energia naturais coincidiram na precisão impressa. Não se observou regressão relevante nesse cenário. As medições não controlaram frequência de CPU, temperatura ou tarefas do Windows. O resultado não demonstra aceleração geral nem cobre todos os tamanhos de mundo.

## Repetição e parecer para 15.2

Com as ferramentas locais de desenvolvimento já configuradas, use o Prompt de Comando na raiz.

~~~bat
call .tools\ambiente.cmd
cmake --build --preset core-release
cmake --build --preset release --target xy_integration
ctest --preset core-release --output-on-failure
build\core-release\xy_tests.exe --gtest_filter=Bio.*
build\core-release\xy_bio_idle.exe
for %n in (100 1000 10000 100000) do build\core-release\xy_biobench.exe %n
.tools\godot\Godot_v4.8-stable_win64_console.exe --headless --path game --script "%CD%\tests\bio_smoke.gd"
~~~

O executável xy_biobench aceita também os argumentos “catalog” e “rules” para exportar as duas tabelas TSV pela saída padrão. Passaram [165 testes C++ e 18 roteiros Godot](testes.txt), incluindo os 155 testes C++ e os 17 roteiros da etapa anterior. O laboratório passou em execução gráfica e sem janela. O Godot sem janela registrou erro de leitura do armazenamento de certificados do Windows. Os testes locais dispensam conexão externa.

**Parecer.** A base permite iniciar o desenho da arquitetura de uma célula experimental, com estoques finitos, seleção de solutos, energia química e retomada por tick. Permanecem pendentes a eletroneutralidade com contraíons explícitos, o trabalho do campo elétrico, tampões e atividades calibrados, permeabilidades por área, competição simultânea por substratos, rastreamento de cadeias extensas e orçamento de processamento por população. A ausência de fixação de N e as restrições de nutrientes continuam valendo nos mundos naturais. A versão não demonstra viabilidade de vida autônoma.
