# Cenários e iluminação

O jogo escolhe o cenário pela dificuldade e troca o ambiente ao selecionar outra
opção no bloco sobre a mesa. A troca preserva a partida e o andamento da animação
do pet; apenas a animação do ambiente recomeça.
O nível padrão continua sendo Intermediário (`--skill 0`).

| Arquivo | Skybox | Dificuldade | Pet | Iluminação |
| --- | --- | --- | --- | --- |
| `1.cfg` | `assets/skybox/1` — arco-íris | Iniciante, −20 | Abelha | Dia claro, luz quente, ambiente azulado. |
| `2.cfg` | `assets/skybox/2` — jardim zen | Fácil, −10 | Panda | Luz difusa neutra com leve tom verde. |
| `3.cfg` | `assets/skybox/3` — pôr do sol | Intermediário, 0 | Raposa | Luz baixa e alaranjada. |
| `4.cfg` | `assets/skybox/4` — planeta com dois sóis | Difícil, 10 | Vaca | Sol normal e sol vermelho menor, móveis, com eclipses. |
| `5.cfg` | `assets/skybox/5` — bosque assombrado | Impossível, 20 | Gato | Pouca luz azulada, névoa e relâmpagos. |

Níveis intermediários da linha de comando usam a opção mais próxima; os pontos
médios (−15, −5, 5, 15) pertencem à opção superior. As faces mantêm os nomes
`right.png`, `left.png`, `top.png`, `bottom.png`, `front.png` e `back.png`,
necessários ao carregamento OpenGL. A numeração identifica a pasta.

## Configuração global

`assets/scenarios/global.cfg` é carregado automaticamente **antes** do cenário.
Ele centraliza materiais e ajustes de sombras iguais nos cinco ambientes;
esses parâmetros não são repetidos nos arquivos numerados. Um cenário
personalizado também herda o global e pode sobrescrever seus valores.

| Parâmetro global | Função |
| --- | --- |
| `diffuseStrength` | Resposta difusa dos materiais. |
| `specularStrength`, `woodSpecularStrength`, `shininess` | Força e concentração dos brilhos, incluindo a madeira. |
| `shadowAutoFit` | `1` ajusta automaticamente a projeção de cada luz; `0` usa os planos manuais. |
| `shadowRadius` | Raio do volume de sombras ao redor do tabuleiro; padrão 20. |
| `shadowFov`, `shadowNear`, `shadowFar` | Abertura em graus e planos de corte do modo manual. |
| `shadowBias`, `shadowMinBias`, `shadowNormalOffset` | Compensações contra autossombreamento; valores altos podem afastar sombras de contato. |

## Configuração de cada ambiente

| Parâmetro | Função |
| --- | --- |
| `skybox` | Pasta com as seis faces PNG. |
| `pet` | Identificador de um dos 24 modelos Kenney em `include/PetCatalog.h`. Cenários 1–5: `Bee`, `Panda`, `Fox`, `Cow`, `Cat`. Padrão: `Fox`. |
| `animation` | `static`, `binary` ou `storm`. |
| `lightPosition` | Posição XYZ da luz principal, voltada para o centro da cena. |
| `lightColor`, `lightIntensity` | Cor RGB e intensidade direta, independente da distância. |
| `ambientColor`, `ambientStrength` | Cor e intensidade nas áreas de sombra. |
| `skyBrightness` | Multiplicador do brilho da skybox. |
| `fogColor`, `fogDensity` | Cor e densidade da névoa; densidade zero a desativa. |

Os pets usam os modelos FBX e animações do pacote Cube Pets, por
[Kenney](https://kenney.nl), sob licença CC0. Para usar outro animal, altere `pet`
para um dos identificadores: `Beaver`, `Bee`, `Bunny`, `Cat`, `Caterpillar`,
`Chick`, `Cow`, `Crab`, `Deer`, `Dog`, `Elephant`, `Fish`, `Fox`, `Giraffe`,
`Hog`, `Koala`, `Lion`, `Monkey`, `Panda`, `Parrot`, `Penguin`, `Pig`, `Polar`, `Tiger`.

### Dois sóis — `4.cfg`

O sol normal e o vermelho são discos desenhados sobre a skybox e fontes de luz
independentes, cada um com seu mapa de sombras. A imagem do deserto permanece
como fundo. O movimento dos discos acompanha a direção da iluminação e das sombras.

- `secondaryLightColor`, `secondaryLightIntensity`: cor e intensidade do sol menor.
- `lightPosition`: direção inicial do sol principal; a órbita calcula as duas
  posições ao longo do tempo.
- `sunRadius`, `secondarySunRadius`: raios aparentes em radianos. O vermelho deve
  ser menor que o principal.
- `orbitPeriod`: duração, em segundos, de uma volta dos sóis no céu.
- `eclipsePeriod`: duração do ciclo relativo; há dois alinhamentos por ciclo.

Os sóis permanecem acima do horizonte e alternam qual fica à frente. O vermelho
oculta parte do maior ao passar à frente, e pode ser totalmente encoberto ao
passar atrás. A luz varia pela área de sobreposição dos discos; o ambiente e a
skybox escurecem junto. Com os períodos padrão, os primeiros eclipses ocorrem
aproximadamente aos 25 e 60 segundos.

### Tempestade — `5.cfg`

- `lightningInterval`: intervalo central entre eventos, em segundos.
- `lightningJitter`: variação dos instantes de início. Com intervalo 12 e variação
  4, os eventos ficam separados por 8 a 16 segundos.
- `lightningStrength`: intensidade da luz azulada dos relâmpagos.

Cada evento sorteia direção, altura e formato ramificado do raio. O clarão tem
três pulsos rápidos com espaçamento e força variáveis; ilumina peças, tabuleiro,
mesa, céu e névoa. Durante o clarão, a luz do relâmpago projeta sombras conforme
a direção sorteada, além das sombras da luz noturna. O mapa de sombras do raio
só é atualizado enquanto sua luz está ativa. Uma nova execução sorteia outra sequência,
sem depender da taxa de quadros.

## Editar e executar

Edite os arquivos de origem e execute `python tools/build.py --run` para copiar
os recursos e abrir o jogo. Também é possível editar as cópias em
`build/windows/bin/assets/scenarios/` e reabrir o executável, sem recompilar;
o próximo build sobrescreve essas cópias.

```powershell
.\build\windows\bin\xadrez.exe --skill 10
.\build\windows\bin\xadrez.exe --scenario assets/scenarios/5.cfg
```

`--scenario` escolhe apenas o ambiente inicial, sem mudar a força do motor.
Ao selecionar outra dificuldade, o cenário correspondente volta a ser aplicado.
Os caminhos são relativos ao executável; caminhos absolutos também são aceitos.
Cada linha contém uma chave e valores separados por espaços; comentários começam
com `#`.

## Luzes locais: lâmpadas, lanternas e velas

Além das duas luzes do ambiente, a cena aceita até **16 luzes locais ativas**.
Elas iluminam automaticamente mesa, peças, tabuleiro, bloco e modelos que usam
`scene.frag`, com a mesma resposta difusa e especular dos materiais existentes.
Nenhuma luz local é adicionada por padrão.

Adicione uma ou mais linhas ao cenário desejado, ou a `global.cfg` para aplicar
a todos os cenários. As luzes do cenário são somadas às globais; `clearLocalLights`
remove as anteriores e permite substituir a lista herdada. A troca de cenário
recarrega essa lista.

```text
# Lâmpada: posição XYZ, cor RGB, intensidade, alcance.
pointLight 5 3 2  1 0.85 0.65  12 14

# Lanterna: posição XYZ, direção XYZ, cor RGB, intensidade, alcance,
# semiângulo interno e externo em graus.
spotLight -5 4 3  0.6 -1 -0.4  1 0.95 0.85  25 16  15 25

# Vela: posição XYZ, cor RGB, intensidade, alcance,
# amplitude da oscilação (0 a 1) e velocidade (> 0).
candleLight 5 0.8 -4  1 0.55 0.18  3 6  0.07 3
```

Posição e alcance usam as unidades do mundo. A intensidade é um multiplicador
artístico, não uma medida em watts. A contribuição cai conforme
`(1 - (distância / alcance)²)² / (1 + distância²)` dentro do alcance e chega a
zero suavemente no limite. A direção da lanterna aponta **da fonte para o alvo**;
não precisa estar normalizada. Os semiângulos devem satisfazer
`0 <= interno < externo < 90`; entre eles, a borda do cone é suavizada.

Na vela, a intensidade varia suavemente entre `intensidade × (1 - amplitude)` e
`intensidade × (1 + amplitude)`, com ruído Perlin unidimensional ao longo
do tempo. A intensidade configurada é o valor base; os picos podem ultrapassá-la.
Amplitude zero desativa a oscilação. Posição e fase diferenciam cada fonte,
independentemente da taxa de quadros.

No candelabro, cada pavio usa amplitude `0.07` (até ±7%) e velocidade entre `2`
e `3.5`, sem multiplicador coletivo de intensidade. A combinação de duas bandas
de ruído Perlin com curva quíntica produz variação contínua, sem sorteios
por quadro. Cada pavio recebe uma seed na criação; fixá-la permite reproduzir
a mesma animação. A cor varia discretamente entre laranja e amarelo, aproximando-se
do amarelo quando a intensidade aumenta. A chama visível acompanha a intensidade
e a cor de sua própria fonte, mantendo sua geometria fixa no pavio. O deslocamento
é aplicado somente à fonte luminosa, movimentando as sombras sem fazer o fogo flutuar.
Valores inválidos e excesso de luzes geram erros com indicação do arquivo e linha.

### Ajustes da chama e das sombras

Os padrões estão em `Light::candle`, em `include/Light.h`. Cada elemento do vetor
público `Candelabrum::lights` pode ser ajustado individualmente antes de
`Table::addProp`, na inicialização de `src/graphics/Application.cpp`:

```cpp
auto &vela = candelabrum->lights.at(0);
vela.intensity = 6.f;
vela.flickerAmount = .07f;
vela.flickerSpeed = 3.f;
vela.movementAmount = .0005f * Light::unitsPerMeter;
vela.movementSpeed = 1.4f;
vela.colorMin = {1, .52f, .16f};
vela.colorMax = {1, .58f, .20f};
vela.shadowSoftness = 1.f;
vela.shadowSoftnessVariation = .08f;
vela.seed = 12345u; // Use um valor diferente para cada pavio.
```

| Campo | Efeito |
| --- | --- |
| `intensity` | Intensidade base; o candelabro mantém `6`, com alcance `14`. |
| `flickerAmount`, `flickerSpeed` | Amplitude relativa e velocidade da intensidade. Amplitude zero fixa a intensidade. |
| `movementAmount`, `movementSpeed` | Deslocamento máximo em unidades do mundo e sua velocidade. Amplitude zero fixa a posição. |
| `colorMin`, `colorMax` | RGB nos extremos de menor e maior energia; valores iguais fixam a cor. |
| `shadowSoftness` | Raio base do PCF em texels; zero mantém apenas a filtragem linear da comparação. |
| `shadowSoftnessVariation` | Variação relativa e contínua do raio do PCF; zero fixa a suavidade. |
| `seed`, `flickerPhase` | Sequência individual e fase adicional, independentes da taxa de quadros. |
| `castsShadow` | Ativa as sombras próprias dessa luz; habilitado por padrão nas fontes locais. |

A cena não possuía escala física declarada. Para calibrar esse efeito, adotou-se
`Light::unitsPerMeter = 20`: uma unidade equivale a 5 cm e um deslocamento
de `0.01` unidade equivale a 0,5 mm. O padrão é ajustado em `Light::candle`.
A amplitude é limitada pelo comprimento do
vetor, com menor movimento vertical, e não aumenta ao escalar o objeto pai.
A posição de repouso continua acompanhando a transformação do objeto.

`candleLight` nos arquivos `.cfg` mantém o formato anterior: RGB fornece o centro
da variação quente; intensidade, alcance, amplitude e velocidade são explícitos.
Os demais ajustes usam os padrões de `Light::candle`; para personalização
individual completa, configure os campos em C++.

### Vincular uma luz a um objeto em C++

`include/Light.h` oferece as fábricas `Light::point`, `Light::spot` e
`Light::candle`. Todo `Object` possui um vetor público `lights`; adicione a fonte
ao objeto antes de entregá-lo à mesa com `Table::addProp`:

```cpp
// lamp é um objeto da sua cena; a posição abaixo é local ao modelo.
lamp->lights.push_back(Light::point({0, 1.5f, 0}, {1, .85f, .65f}, 12, 14));

flashlight->lights.push_back(Light::spot({0, 0, -.3f}, {0, 0, -1}));
candle->lights.push_back(Light::candle({0, .8f, 0}));
```

As luzes acompanham a posição, rotação e transformação dos pais do objeto. O
alcance permanece em unidades do mundo, mesmo ao escalar o modelo. Configure
`enabled = false` para desligar uma fonte. O limite considera juntas as luzes
ativas do cenário e dos objetos, e um excesso gera erro em vez de descartar luzes.
Objetos compostos novos devem sobrescrever `collectLights`, chamar a implementação
de `Object` e coletar os filhos usando `model(parent)`, como faz `Table`.

Para o bulbo ou a chama parecer aceso, após `shader.object(...)` e antes de
desenhar sua malha, chame `shader.emission({1, .55f, .18f})`. Essa emissão se soma
à iluminação, funciona mesmo no escuro e é zerada no próximo `shader.object(...)`.
Ela representa o brilho da superfície; a fonte `Light` ilumina o entorno.
Não há efeito de halo ou bloom.

As sombras dos sóis e relâmpagos continuam funcionando. As velas projetam sombras
omnidirecionais em seis faces por luz, usando a mesma passagem de profundidade
existente e um único `sampler2DArrayShadow` do OpenGL 3.3. O geometry shader
`shaders/local_shadow.geom` distribui uma submissão da cena entre as seis faces,
reutilizando `shadow.vert` e `shadow.frag`. O PCF 3 × 3 varia
suavemente, sem distorcer o mapa; o movimento das sombras vem da posição da fonte.
Cada amostra considera a inclinação do plano receptor para evitar acne em
superfícies rasantes, e as consultas atravessam as bordas entre faces.
As normais do fogo não afetam sua emissão: as chamas são desenhadas apenas na
passagem transparente, sem escrever profundidade nem projetar sombras. O corpo
da vela e o suporte continuam ocultando luz normalmente.

`include/LocalShadows.h` define resolução de `512 × 512` por face e limite de
atualização de `30 Hz`. As camadas são alocadas apenas para fontes com sombras;
cor, energia e suavidade são atualizadas a cada quadro sem renderizar novamente
a profundidade. Entre atualizações, a consulta usa a posição que gerou cada
mapa. O limite de atualização também contempla o movimento das peças e do mascote.
O cache diferencia a geometria estática da dinâmica e conserva uma base de
profundidade para a mesa, o candelabro e o bloco. Mudanças apenas nas peças, no
mascote ou no braço reutilizam essa base; mudanças na posição da luz ou nos
modelos estáticos a atualizam. Fontes e geometria imóveis reutilizam o mapa
completo, mesmo quando a intensidade, a cor ou o PCF variam.
Luzes pontuais e lanternas também projetam sombras por padrão; `castsShadow = false`
desativa esse caminho por fonte. As luzes locais não alteram a skybox nem
produzem feixes volumétricos na névoa.
