# Astronomia e energia das superfícies · 0.9.0

O Projeto XY representa uma região de um planeta com órbita circular. O Sol é uma fonte externa e o espaço é a fronteira de troca térmica. A temperatura tem origem no inventário inicial de energia, na radiação e nos contatos entre materiais. **O modelo não prevê o clima terrestre.** Não há atmosfera dinâmica, radiação difusa, efeito estufa, nuvens, ventos, relevo projetando sombras, hidrologia dinâmica ou processos biológicos.

## Relógio e geometria

A versão **1** de [Planet, Sky e Budget](../engine/physics/solar.hpp) reúne os parâmetros da região. O dia solar tem 86.400 s, o ano orbital tem 365,2422 dias e a inclinação axial é de 23,44°. A irradiância normal acima do horizonte é 1.361 W/m². A inclinação e a irradiância seguem os valores de referência da [NASA, Earth Fact Sheet](https://nssdc.gsfc.nasa.gov/planetary/factsheet/earthfact.html). O período adotado é o ano médio definido para o projeto. A estrela é pontual e sua distância é constante. Não se integram forças gravitacionais entre astros.

O instante zero da órbita é a meia-noite do equinócio de março, quando a declinação cruza zero rumo ao norte. Um universo novo começa por padrão **às 12 h do dia 1 do ano 1, latitude 23,5° S**. A escolha dá luz imediata para inspecionar o mundo. A hora inicial pode ser ajustada no tick zero. A longitude geográfica foi absorvida na época. Toda a região compartilha a mesma hora solar média e latitude. O modelo omite fusos, horário de verão, anomalias orbitais e equação do tempo.

Com D = 86.400 s, Y = 365,2422 D, t = época + ticks / Hz e resto positivo mod, o [núcleo](../engine/physics/solar.cpp) calcula

- hora solar em segundos = t mod D. A apresentação divide esse resto por 3.600 e 60 para exibir horas, minutos e segundos.
- dia absoluto = 1 + piso(t / D), ano = 1 + piso(t / Y), dia orbital = 1 + piso((t mod Y) / D).
- longitude solar λ = 2π (t mod Y) / Y. A fase da rotação em relação às estrelas é (2π t / D + λ) mod 2π.
- declinação δ = asin(sen ε · sen λ), com ε igual à inclinação axial. Ângulo horário H = 2π (t mod D) / D − π.
- para latitude φ, vetor na base leste, norte e cima com componentes E = −cos δ sen H, N = cos φ sen δ − sen φ cos δ cos H e U = sen φ sen δ + cos φ cos δ cos H.
- altura = asin U e azimute = atan2(E, N) entre 0 e 360° no sentido horário. Na vertical o azimute é indeterminado e a convenção de saída é zero.

O dia absoluto muda à meia-noite. O dia orbital do painel conta intervalos de 24 h desde o equinócio anual. O intervalo de número 366 é parcial porque o ano termina após 365,2422 dias. O calendário não usa anos civis nem correção bissexta. Na metade norte, os quatro quadrantes de λ começam em primavera, verão, outono e inverno. A metade sul usa a sequência defasada de dois quadrantes. No equador os nomes seguem a convenção norte. Solstícios e equinócios correspondem aos extremos e zeros da declinação. São estações astronômicas, sem ajuste de temperatura predefinido.

O semiarco diurno vale acos(−sen φ sen δ / (cos φ cos δ)), com δ instantânea mantida fixa para estimar aquele dia. Nascer e pôr ocorrem ao meio-dia menos ou mais esse ângulo convertido em tempo. Os extremos de U e o caso de Sol rente ao horizonte são verificados antes da divisão. Em dia ou noite polar não se inventam horários de cruzamento. O horizonte geométrico usa 0°, sem refração nem raio aparente. Valores de |U| abaixo de 10⁻¹³ são arredondados a zero. As expressões de posição e ângulo horário seguem as convenções da [NOAA](https://gml.noaa.gov/grad/solcalc/solareqns.PDF), com as simplificações acima.

## Fluxo solar e balanço

Para U ≤ 0, a irradiância direta é zero até nas encostas. Para U > 0, I = S max(0, n · s), onde s é a direção solar e n é a normal unitária da face. No plano horizontal, I = S max(0, U). Água e gelo têm face plana. Em terra, o gradiente existente fornece n = normalizar(−∂z/∂x, +∂z/∂y, 1) porque o eixo Y do mapa cresce para sul. A área efetiva da face é a área horizontal da célula dividida por n vertical. A aproximação local de plano tangente ignora ocultação por outras encostas. Os valores de uma área montanhosa podem superestimar o total real sob Sol baixo.

I é potência por área em W/m². Sua integral por tempo é exposição em J/m². Para área A em m² e tempo Δt em s, a energia que chega é I A Δt em J. A parcela refletida é α I A Δt. A absorvida é (1 − α) I A Δt. Somente a absorvida entra no estoque. A emissão térmica líquida para uma fronteira isotrópica fixa de **3 K** é

    P = ε σ A (T⁴ − Tref⁴)
    ΔE = Qabsorvida − P Δt + Qcondução líquida

A fronteira é uma aproximação de espaço frio. Abaixo de 3 K o fluxo líquido se inverte. A constante σ = 5,670374419 × 10⁻⁸ W m⁻² K⁻⁴ segue o [NIST, CODATA](https://physics.nist.gov/cgi-bin/cuu/Value?sigma). O modelo usa uma face emissora por célula. A solução implícita encontra H final em H + P(T(H)) Δt = H inicial + Qabsorvida. Newton com intervalo limitado e bisseção mantém o estado no domínio térmico, inclusive nos patamares de calor latente. Se as condições experimentais exigirem mais de 2.000 K, a curva é recusada. Uma correção por superfície guarda frações de joule que não cabem no arredondamento do estoque. A soma das entalpias e energias sensíveis usa compensação numérica.

### Referências de superfície

O [catálogo de materiais](../engine/materials/material_catalog.cpp) separa a refletância solar α da emissividade infravermelha ε. Os coeficientes abaixo são escolhas representativas para o simulador. Variam na natureza com textura, banda espectral, umidade e ângulo. As faixas para areia, solo, gelo e água se baseiam na [tabela de propriedades de superfícies da Universidade de Utah](https://www.inscc.utah.edu/~krueger/5220/SEB-extra.pdf#page=4), na [tabela de albedos de Earth Observation](https://eopublications.au/content/support/Vol1A%20150%2020251004%2B.pdf#page=101) e nas [referências térmicas do RIT](https://dirsig.cis.rit.edu/docs/new/thermal_cookbook.html). Para as rochas, a variação entre amostras é ilustrada pelas [National Academies](https://www.nationalacademies.org/read/12024/chapter/7) e pelas [medições de Mineo e Pappalardo](https://doi.org/10.3390/app11093773). As subdivisões por litologia são hipóteses ajustáveis, sem calibração para a seed.

| Superfície | α | ε |
|---|---:|---:|
| Água | 0,07 | 0,96 |
| Gelo sem neve | 0,35 | 0,96 |
| Areia seca | 0,40 | 0,90 |
| Solo mineral | 0,25 | 0,94 |
| Rocha genérica | 0,20 | 0,93 |
| Granito | 0,25 | 0,92 |
| Basalto | 0,12 | 0,95 |
| Calcário | 0,35 | 0,94 |
| Arenito | 0,30 | 0,91 |
| Argila | 0,23 | 0,95 |
| Cascalho | 0,22 | 0,93 |
| Sedimentos | 0,18 | 0,95 |

A rotina de propriedades interpola água e gelo pela fração sólida do estado térmico existente. A geometria hídrica fica fixa. A camada não perde massa por evaporação e a fração não sólida mantém os coeficientes de água. A representação de vapor nessa geometria tem validade limitada. As referências de outros materiais permanecem constantes. Os controles da bancada podem substituir α e ε sem mudar o catálogo.

## Integração e diagnóstico

[Simulation](../engine/simulation/simulation.cpp) registra radiação depois da mecânica e antes da condução. Mantém 60 Hz e o agendamento químico anterior. O sistema verifica o tick e só integra às fronteiras de um segundo simulado. O Sol é avaliado no ponto médio de cada intervalo compartilhado. A [rede térmica](../engine/physics/thermodynamics.cpp) armazena o último tick integrado de cada região. Uma ativação tardia começa naquele tick. Mudar a latitude liquida antes o tempo pendente com a latitude anterior. Pausar e salvar entre fronteiras conserva o intervalo pendente. Os contadores representam intervalos concluídos, com atraso inferior a um segundo simulado. Não há trabalho proporcional às 16.777.216 células por tick.

Cada uma das até 16 regiões ativas cobre no máximo 32 × 32 células. O primeiro sólido exposto recebe a radiação, com prioridade para cobertura e depois substrato. Onde há água, a massa dos primeiros 0,50 m ou da profundidade disponível, se menor, é representada por uma única amostra do inventário hídrico, com temperatura inicial interpolada. Essa massa já pertence ao mundo. Não é somada ao inventário geográfico. O fundo da lâmina é isolado nesta etapa. As conexões de condução preexistentes continuam entre os sólidos. Superfícies inativas admitem diagnóstico óptico, usando água líquida de referência quando molhadas. Não possuem temperatura física nem emitem no balanço.

O balanço aberto do terreno distingue incidente, refletida, absorvida e emitida. As últimas duas parcelas já aparecem na contabilidade de entrada e saída da rede. Somá-las novamente duplicaria a energia. A condução indica o valor absoluto transferido uma vez por contato. A soma líquida interna é zero. Os resíduos exibidos são incidente menos refletida e absorvida, e estoque atual menos estoque inicial e entradas líquidas. A química, a mecânica e a bancada térmica continuam nos balanços próprios. Nenhum recipiente experimental recebe a luz da célula à qual foi associado.

No Godot, o [shader](../game/rendering/geography.gdshader) usa normais e albedo quantizados em RGBA8 sob demanda e a direção solar compartilhada. Os mapas são aproximações visuais. O inspetor consulta valores em precisão dupla. Temperatura e emissão recebem mosaicos esparsos de regiões ativas. A sombra noturna só afeta o mapa natural. A câmera usa deslocamento relativo dividido pelo zoom no arraste e velocidade por segundo no teclado. A roda mantém o ponto sob o cursor salvo quando o limite do mundo exige recentrar. O menu, os painéis e a seleção são tratados antes da navegação.

## Laboratório

**Laboratório solar** abre a página do universo. **Prévia isolada** usa latitude, dia do ano, hora solar, inclinação e orientação próprios. A comparação de duas faces de 1 m² usa as mesmas condições de incidência. A massa e a temperatura inicial de cada amostra são independentes. As curvas começam à meia-noite do dia escolhido. A hora da prévia serve à inspeção instantânea. A comparação diária integra 1.440 passos de 60 s e mostra 145 pontos. A anual usa 366 intervalos iguais de 144 passos cada, aproximadamente dez minutos por passo. Mostra irradiância média por intervalo para evitar amostrar só o meio-dia. A temperatura e o estoque são instantâneos nos extremos dos intervalos, cujos horários locais variam. A série anual não representa médias climáticas. Nos gráficos, ΔE mede a mudança de estoque relativa ao instante inicial e o resíduo testa ΔE − (Qabsorvida − Qemitida).

## Persistência

O contêiner XYWORLD v1 mantém o índice SQLite e a compressão existentes. O motor 900 grava a terceira posição de camada no bloco térmico e um bloco 8 com versão solar, parâmetros, época, latitude, último tick integrado por região, quatro somas em precisão estendida e correções numéricas. Reconstrói normais e posição solar. As versões 700 e 800 carregam com contadores zerados no tick gravado, seguindo a mesma época padrão sem aquecimento retroativo. A rede preserva os estoques sólidos, os experimentos e a química existente. Cada gravação cria outra revisão. A retenção de automáticos verifica a versão do motor e conserva as revisões anteriores à atualização. Câmera, iluminação opcional, curvas de prévia e imagens são locais à sessão.

[Resultados dos ensaios, capturas e reprodução](etapa09-medicoes.md)
