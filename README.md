# iRobot Roomba 600: Estudo de Sistema Embarcado

**Disciplina:** Fundamentos de Sistemas Embarcados 2026/1  
**Repositório:** Fork de [fse_fga/trabalhos-2026_1/trabalho-2-2026-1](https://gitlab.com/fse_fga/trabalhos-2026_1/trabalho-2-2026-1)

## Integrantes

| Nome Completo | Matrícula |
|---------------|-----------|
| Maykon Júnio dos Santos Soares | 211030863 |
| Millena de Abreu Queiroz | 202046283 |
| Vinicius Alves Freitas Livramento | 190039116 |

---

## 1. Descrição do Produto

### 1.1 Funções Principais, Público-alvo e Contexto de Uso

O iRobot Roomba 600 é uma linha de aspiradores robóticos autônomos lançada em 2012, posicionada como o segmento de entrada do portfólio da iRobot. Os modelos da série incluem o 614, 620, 630, 650, 655, 675 e 690, diferenciando-se principalmente por acessórios e conectividade.

**Funções principais:**
* Aspiração autônoma de pisos duros e carpetes
* Desvio de obstáculos e bordas (escadas, desníveis)
* Seguimento de paredes para limpeza de bordas
* Retorno automático à base de recarga
* Limpeza em espiral para concentração de detritos (modo Spot)
* Agendamento de limpeza (modelos com WiFi: 675, 690)

**Público-alvo:** Consumidores residenciais que buscam automação básica de limpeza, especialmente donos de animais domésticos e usuários com rotina ocupada.

**Contexto de uso:** Ambientes residenciais internos com superfícies regulares. A série 600 é projetada para operar sem supervisão em cômodos com mobília, tapetes e soleiras entre cômodos [[1]](#ref1).

### 1.2 Componentes e Sensores Utilizados

| Componente | Quantidade | Função |
|------------|:----------:|--------|
| Sensor IR de queda (*cliff*) | 4 | Detecta bordas e desníveis para evitar quedas |
| Sensor de colisão (*bump*) | 2 | Chaves mecânicas frontais para detecção de obstáculos |
| Sensor IR de parede | 1 | Seguimento lateral de paredes e móveis |
| Encoder óptico de roda | 2 | Medição de rotação para odometria |
| Sensor de sujeira (*dirt detect*) | 1 | Microfone piezelétrico que detecta impacto de detritos |
| Receptor IR de dock | 1 | Detecção do sinal infravermelho da base de recarga |
| Motor DC de tração | 2 | Movimentação diferencial das rodas |
| Motor DC de escova lateral | 1 | Varredura lateral para acumular detritos |
| Motor DC de escova principal | 1 | Agitação e captação de detritos do piso |
| Motor do ventilador/sucção | 1 | Geração de vácuo para aspiração |
| Bateria NiMH | 1 | Fonte de energia (1.800 mAh, 14,4 V) [[2]](#ref2) |

O processador central é baseado em arquitetura ARM, responsável por executar o algoritmo de navegação iAdapt 1.0 e gerenciar todos os periféricos [[3]](#ref3).

### 1.3 Tecnologias de Comunicação e Controle Embarcadas

**iRobot Open Interface (OI):**
O protocolo principal de comunicação e controle é o *Open Interface*, especificado e publicado oficialmente pela iRobot. Trata-se de um protocolo serial UART com as seguintes características [[3]](#ref3):

| Parâmetro | Valor |
|-----------|-------|
| Conector | Mini-DIN de 7 pinos (série 500/600/700) |
| Baud rate padrão | 115.200 bps |
| Tensão lógica | 5 V TTL |
| Modos de operação | Passive, Safe e Full |
| Dados disponíveis | Todos os sensores consultáveis via pacotes estruturados |

**Comunicação IR com base de recarga:**
A base emite um sinal IR codificado em dois feixes (campo próximo e campo remoto). O Roomba detecta esses feixes pelo receptor frontal e navega guiado por eles até encaixar nos contatos de recarga.

**WiFi (modelos 675/690):**
Os modelos superiores da série 600 incorporam módulo WiFi 802.11 b/g/n para integração com o aplicativo iRobot HOME, permitindo agendamento e acionamento remoto via smartphone.

### 1.4 Fotos e Ilustrações

**Vista superior — iRobot Roomba (série 700, design idêntico à série 600):**

![iRobot Roomba vista superior](images/roomba600_vista_superior.jpg)

> Fonte: [Wikimedia Commons](https://commons.wikimedia.org/wiki/File:IRobot-Roomba-Top-view-01.jpg) — Licença Creative Commons CC BY-SA 3.0

Para teardown detalhado com fotos internas dos componentes, consultar: [iFixit — iRobot Roomba 630 Teardown](https://www.ifixit.com/Teardown/iRobot+Roomba+630+Teardown/8438)

---

## 2. Análise Técnica do Funcionamento

### 2.1 Módulos do Sistema

O Roomba 600 pode ser dividido em cinco módulos funcionais interdependentes:

```mermaid
graph TD
    CTRL["MÓDULO DE CONTROLE\nProcessador ARM / iAdapt 1.0"]

    SENS["SENSORIAMENTO\nCliff IR x4\nBump x2\nParede IR\nDirt detect\nDock IR"]

    LOCO["LOCOMOÇÃO\nMotor DC Esq.\nMotor DC Dir.\nEncoder x2\nRoda livre"]

    LIMP["LIMPEZA\nEscova lateral\nEscova principal\nVentilador"]

    ENER["ENERGIA\nBateria NiMH 14,4V\nContatos dock\nCirc. de carga"]

    CTRL --> SENS
    CTRL --> LOCO
    CTRL --> LIMP
    CTRL --> ENER
    SENS --> CTRL
```

**Módulo de sensoriamento:** Concentra todos os sensores de percepção do ambiente. Os sensores cliff e bump são lidos em alta frequência pelo processador para reação reativa a obstáculos.

**Módulo de locomoção:** Acionamento diferencial com dois motores DC independentes. A diferença de velocidade entre as rodas determina a trajetória (reto, curva, rotação no próprio eixo).

**Módulo de limpeza:** Três motores independentes permitem ativar escova lateral, escova principal e ventilador de forma combinada ou separada conforme o modo de operação.

**Módulo de controle:** Processador ARM central que executa o algoritmo iAdapt, gerencia a máquina de estados do OI e sincroniza todos os subsistemas.

**Módulo de energia:** Bateria NiMH de 14,4 V com circuito dedicado de carregamento. O sistema detecta automaticamente quando a tensão cai abaixo do limiar e inicia o retorno ao dock.

### 2.2 Tecnologias Críticas

**Algoritmo de navegação iAdapt 1.0 (cobertura de área):**
O iAdapt é o algoritmo proprietário de navegação reativa da iRobot. Combina três comportamentos:

1. **Espiral:** ao iniciar, o Roomba expande em espiral crescente para cobrir área aberta
2. **Aleatório com rebote:** ao colidir com obstáculo, gira um ângulo pseudo-aleatório e avança
3. **Seguimento de parede:** após colisão, segue a parede/obstáculo lateralmente por um trecho

Este modelo de navegação reativa é baseado na arquitetura de subsunção (*subsumption architecture*) proposta por Brooks, onde comportamentos simples combinados emergem em comportamento de cobertura eficiente sem necessidade de mapa [[4]](#ref4).

**Odometria por encoders de roda:**
A posição relativa do robô é estimada pela contagem de pulsos dos encoders ópticos em cada roda. A posição é atualizada a cada ciclo com base no modelo cinemático diferencial:

```
Δx = Δs · cos(θ)
Δy = Δs · sin(θ)
Δθ = (ΔdR − ΔdL) / L
```

Onde `Δs` é o deslocamento médio, `θ` é o ângulo atual e `L` é a distância entre rodas. O acúmulo de erro é inerente ao método (deriva) [[5]](#ref5).

**Protocolo Open Interface (OI):**
Protocolo serial aberto que permite controle externo completo do Roomba via UART. Define a máquina de estados (Passive, Safe, Full), o conjunto de comandos e o formato dos pacotes de telemetria dos sensores. Amplamente utilizado em pesquisa acadêmica como plataforma experimental [[3]](#ref3).

**Gerenciamento de bateria NiMH:**
O circuito embarcado monitora tensão e temperatura da bateria, controla a corrente de carga em dois estágios (carga rápida e flutuação) e implementa proteção contra sobrecarga e descarga profunda. A autonomia típica é de 60 minutos por ciclo de carga.

---

## 3. Proposta de Reprodução com ESP32

### 3.1 Descrição Conceitual

Uma versão simplificada das funcionalidades do Roomba 600 poderia ser implementada com uma ESP32 atuando como unidade central de controle, lendo os sensores, tomando decisões simples e controlando os motores.

Em uma primeira versão, o robô precisaria apenas conseguir andar para frente, desviar quando batesse em algum obstáculo e evitar cair em bordas ou escadas. Em vez de tentar reproduzir todos os recursos do Roomba original, a proposta foca no comportamento mais básico de navegação.

O início da limpeza poderia ser feito por um botão físico de *start/stop* ligado a uma GPIO da ESP32. Essa ideia é compatível com o comportamento geral do Roomba original, que possui botão de limpeza e comandos de início de ciclo no Open Interface. Ao apertar o botão, a ESP32 iniciaria um ciclo simples de limpeza. Durante esse ciclo, o robô andaria para frente e reagiria aos sensores de colisão e de borda. Se o botão fosse pressionado novamente, o ciclo seria interrompido e os motores seriam desligados.

Além disso, o firmware poderia definir um tempo fixo de limpeza, como 5 ou 10 minutos. Quando esse tempo acabasse, a própria ESP32 encerraria o ciclo automaticamente. Isso deixaria o protótipo mais fácil de demonstrar e daria ao sistema um comportamento mais próximo de um produto real, mesmo sem usar mapeamento ou retorno automático à base.

Para detectar bordas (*cliff*), uma solução compatível com a lista de componentes disponível seria usar módulos do tipo **seguidor de linha**, posicionados na parte inferior do robô. A lista fornecida pela disciplina é genérica e não especifica o modelo exato do sensor, então um módulo comum baseado em **TCRT5000** pode ser usado como referência prática. Esses sensores reflexivos permitiriam perceber mudanças bruscas de superfície e ajudar a evitar quedas em bordas ou escadas.

Para detectar colisões frontais, poderiam ser usados sensores simples de contato, como **sensor de toque**, **sensor de impacto** ou **sensor de choque**, todos compatíveis com a lista disponível. Como a lista também não especifica o módulo exato, uma referência prática seria um módulo de vibração/choque como o **SW-420** ou um módulo simples de toque/chave de contato, dependendo do material disponível em laboratório. Quando o robô tocasse em um obstáculo, a ESP32 receberia esse sinal e poderia mandar o sistema parar, recuar e girar antes de seguir em outra direção.

O acionamento dos motores de tração poderia ser feito com o **driver para motores L298N**, que aparece na lista de componentes disponível. A ESP32 geraria sinais PWM para controlar a velocidade e sinais digitais para definir o sentido de rotação de cada roda.

Para alimentar o sistema, seria necessário um conjunto simples de bateria e regulação de tensão. A bateria forneceria energia aos motores e ao driver, enquanto a ESP32 precisaria receber uma tensão adequada por meio de regulador ou conversor DC-DC. Mesmo em um protótipo simples, esse bloco de alimentação é importante para integrar corretamente controle, sensores e acionamento.

Na parte de software, não seria necessário desenvolver tudo do zero. Para um protótipo acadêmico, uma opção prática seria usar **MicroPython** na ESP32, aproveitando bibliotecas prontas para leitura de GPIO, PWM, temporização e controle básico de periféricos. Nesse caso, o software poderia ser organizado em rotinas simples: leitura dos sensores, controle do botão de *start/stop*, temporizador do ciclo de limpeza e lógica de navegação reativa. Caso o grupo quisesse uma implementação mais próxima de firmware tradicional, o mesmo comportamento também poderia ser desenvolvido em **ESP-IDF**, mas com maior complexidade de desenvolvimento.

Com esses componentes, a navegação seria reativa. Ou seja, o robô não montaria mapa do ambiente nem saberia exatamente onde já passou. Ele apenas andaria para frente e mudaria de direção quando detectasse uma colisão ou uma borda, repetindo esse comportamento ao longo da limpeza.

**Versão mínima viável sugerida para protótipo acadêmico:**

- ESP32 como controlador central
- 1 botão físico de start/stop
- bateria e regulador de tensão para alimentação do sistema
- 2 motores DC de tração com driver L298N
- 1 ou 2 sensores de toque, impacto ou choque para colisão frontal
- 2 módulos seguidores de linha voltados para o piso para detectar borda
- tempo fixo de limpeza definido em firmware
- navegação reativa básica: andar, bater, recuar, girar e continuar

Nessa versão mínima, encoders, sensor lateral de parede, receptor de *dock* e dashboard por WiFi podem ser omitidos sem comprometer a demonstração do conceito central.

**Componentes propostos:**

Os componentes abaixo foram ajustados para ficar alinhados com a lista disponibilizada na disciplina. Como essa lista descreve categorias genéricas, a coluna de modelo sugerido traz apenas uma referência prática de módulo que poderia ser usado no protótipo.

| Função no protótipo | Componente | Origem | Modelo sugerido | Observações |
|--------------------|------------|--------|-----------------|-------------|
| Controle embarcado | ESP32 | Infraestrutura do protótipo | ESP32 DevKit | Executa a lógica de controle e lê os sensores |
| Software embarcado | Ambiente de programação | Infraestrutura do protótipo | MicroPython | Permite implementar a lógica sem desenvolver tudo do zero |
| Controle de início/parada | Botão | Lista disponibilizada | Push button 12x12 mm | Inicia e interrompe o ciclo de limpeza |
| Alimentação | Bateria + regulador de tensão | Infraestrutura do protótipo | Bateria recarregável + conversor DC-DC | Alimenta ESP32, driver e motores |
| Detecção de queda/borda | Seguidor de linha | Lista disponibilizada | Módulo seguidor de linha com TCRT5000 | Pode ser posicionado na parte inferior para perceber borda |
| Detecção de colisão | Sensor de toque / sensor de impacto / sensor de choque | Lista disponibilizada | Módulo SW-420 ou chave de contato simples | Detecta contato frontal com obstáculo |
| Acionamento dos motores | Driver para motores L298N | Lista disponibilizada | Módulo ponte H L298N | Permite controlar sentido e velocidade dos motores |
| Locomoção | Motores DC de tração | Infraestrutura do protótipo | Motores DC com caixa de redução | Fazem o deslocamento do robô |
| Sinalização sonora opcional | Buzzer ativo ou passivo | Lista disponibilizada | Módulo buzzer 5 V | Pode avisar início e fim do ciclo |

### 3.2 Diagrama de Blocos

O diagrama de blocos abaixo representa a arquitetura mínima proposta para a reprodução simplificada do sistema com ESP32.

```mermaid
graph TD
    SENS_CLIFF["Sensores de borda\nSeguidor de linha"]
    SENS_BUMP["Sensores de colisão\nToque / impacto / choque"]
    BTN["Botão\nStart / Stop"]
    PWR["Bateria +\nRegulador"]

    ESP32["ESP32\nMicroPython"]

    DRV["Motor Driver\nL298N"]
    ML["Motor\nEsquerdo"]
    MR["Motor\nDireito"]

    SENS_CLIFF --> ESP32
    SENS_BUMP --> ESP32
    BTN --> ESP32
    PWR --> ESP32
    PWR --> DRV

    ESP32 --> DRV
    DRV --> ML
    DRV --> MR
```

### 3.3 Limitações e Desafios Esperados

- O algoritmo de cobertura precisaria ser implementado do zero. O Roomba 600 utiliza uma estratégia proprietária de navegação reativa, e a reprodução com ESP32 exigiria desenvolver a lógica de desvio de obstáculos, retorno à área não coberta e decisão de encerramento da limpeza.
- A integração mecânica está fora do escopo do estudo. A montagem real exigiria projeto de chassi, posicionamento dos sensores, fixação dos motores, rodas, escovas, reservatório de poeira e distribuição adequada de peso.
- Não há um sensor de sujeira equivalente direto na proposta. O Roomba original possui sensores dedicados para detecção de sujeira, enquanto a reprodução com ESP32 dependeria apenas de tempo de limpeza, padrões de movimento ou sensores adicionais.
- A versão mínima proposta também não inclui sensores de *wheel drop* ou sensor lateral de parede, presentes no produto original, então a percepção do ambiente fica mais limitada.
- Sensores reflexivos como os módulos seguidores de linha exigem calibração e podem sofrer interferência de cor, refletividade e iluminação do ambiente, o que pode afetar a detecção correta de bordas.
- O driver L298N é simples e comum em protótipos, mas apresenta baixa eficiência e queda de tensão significativa.
- Como a proposta é simplificada, ela não inclui recursos mais avançados do produto original, como retorno automático à base, mapeamento do ambiente e controle mais preciso do deslocamento.

---

## 4. Pesquisa Bibliográfica e Tecnológica

### 4.1 Artigos sobre Tecnologias do Produto

#### Artigo 1: A Comprehensive Survey on Coverage Path Planning for Mobile Robots in Dynamic Environments

| Campo | Informação |
|-------|------------|
| **Autores** | Jayalakshmi KP, Nair VG, Sathish D |
| **Revista** | IEEE Access |
| **Ano** | 2025 |
| **Volume/Páginas** | v. 13, p. 60158-60185 |
| **DOI** | 10.1109/ACCESS.2025.3556446 |
| **Link** | [https://ieeexplore.ieee.org/document/10946186/](https://ieeexplore.ieee.org/document/10946186/) |

**Resumo:** Este artigo apresenta uma revisão abrangente dos algoritmos de *Coverage Path Planning* (CPP) para robôs móveis em ambientes dinâmicos. Discute as principais categorias de algoritmos (baseados em grade, baseados em mapa topológico e métodos reativos), análise comparativa de desempenho e limitações em cenários reais. O trabalho é diretamente relevante ao Roomba 600, cujo algoritmo iAdapt 1.0 implementa uma estratégia reativa de cobertura baseada em comportamentos combinados, exatamente uma das categorias analisadas no survey.

#### Artigo 2: Wheel-INS: A Wheel-Mounted MEMS IMU-Based Dead Reckoning System

| Campo | Informação |
|-------|------------|
| **Autores** | Xiaoji Niu, Yibin Wu, Jian Kuang |
| **Revista** | IEEE Transactions on Vehicular Technology |
| **Ano** | 2021 |
| **Volume/Páginas** | v. 70, p. 9814-9825 |
| **DOI** | 10.1109/TVT.2021.3107632 |
| **Link IEEE** | [https://ieeexplore.ieee.org/document/9524467/](https://ieeexplore.ieee.org/document/9524467/) |
| **Link aberto (arXiv)** | [https://arxiv.org/abs/1912.07805](https://arxiv.org/abs/1912.07805) |

**Resumo:** O artigo propõe um sistema de *dead reckoning* baseado em IMU MEMS montado na roda de robôs com tração diferencial, atingindo deriva de posição inferior a 1,8% da distância total percorrida. O método é relevante para o Roomba 600, que utiliza encoders ópticos nas rodas para odometria. Ambas as abordagens estimam posição por integração de deslocamentos, e a limitação de acúmulo de erro discutida no artigo é exatamente o desafio central da navegação por dead reckoning presente no Roomba.

#### Artigo 3: Obstacle Detection in Infrared Navigation for Blind People and Mobile Robots

| Campo | Informação |
|-------|------------|
| **Autores** | I. Papagianopoulos, G. De Mey, A. Kos, B. Wiecek, V. Chatziathasiou |
| **Revista** | Sensors (MDPI) |
| **Ano** | 2023 |
| **Link** | [https://doi.org/10.3390/s23167198](https://doi.org/10.3390/s23167198) |

**Resumo:** O artigo explora a detecção de obstáculos e cantos através da termografia infravermelha. Relacionando ao Roomba, a aplicação desta tecnologia passiva permite que o robô antecipe obstáculos estruturais (como quinas de paredes) captando a diferença de gradiente térmico do ambiente, reduzindo a dependência de colisões mecânicas frontais (bumpers) e poupando a bateria que seria gasta em manobras de reversão.

#### Artigo 4: Influence of Control System Architecture on Mobile Robot Stability and Performance

| Campo | Informação |
|-------|------------|
| **Autores** | Maciej Salwa, Izabela Krzysztofik |
| **Revista** | Sensors (MDPI) |
| **Ano** | 2025 |
| **Link** | [https://www.mdpi.com/1424-8220/25/23/7353/pdf](https://www.mdpi.com/1424-8220/25/23/7353/pdf) |

**Resumo:** O artigo analisa empiricamente como a escolha e a organização da arquitetura de software em microcontroladores impacta diretamente o erro do controle PID. Para o Roomba, ter um sistema de tempo real livre de "jitter" é vital: garante que a leitura dos sensores perimetrais e a resposta da tração diferencial ocorram sem latência imperceptível, evitando oscilações na trajetória ou batidas fortes que danificariam a carcaça.

### 4.2 Artigos sobre Aplicação / Uso do Produto

#### Artigo 5: Indoor Positioning and Path Planning Platform for iRobot Create 2 Sweeping Robot

| Campo | Informação |
|-------|------------|
| **Autores** | Rung-Shiang Cheng, Wei-Jun Hong, Jhe-Lin Li, Kawuu W. Lin |
| **Revista** | Advances in Science, Technology and Engineering Systems Journal |
| **Ano** | 2019 |
| **Link** | [https://www.astesj.com/publications/ASTESJ_040327.pdf](https://www.astesj.com/publications/ASTESJ_040327.pdf) |

**Resumo:** O artigo descreve como transformar o hardware de um iRobot Create 2 em uma plataforma avançada conectando-o a um sistema embarcado (Raspberry Pi) e receptores BLE iBeacon. Isso evidencia o valor do Roomba na academia: os pesquisadores não perdem tempo criando mecânicas, concentrando-se puramente na lógica do sistema embarcado para posicionamento interno, evasão e telemetria de sensores, acelerando a fase de prototipagem em aplicações de cidades e lares inteligentes.

#### Artigo 6: Lessons learned from robotic vacuum cleaners entering the home ecosystem

| Campo | Informação |
|-------|------------|
| **Autores** | F. Vaussard, J. Fink, V. Bauwens, P. Rétornaz, D. Hamel, P. Dillenbourg, F. Mondada |
| **Revista** | Robotics and Autonomous Systems |
| **Ano** | 2014 |
| **Link** | [https://doi.org/10.1016/j.robot.2013.09.014](https://doi.org/10.1016/j.robot.2013.09.014) |

**Resumo:** O trabalho estuda holisticamente a introdução de robôs aspiradores nas casas, aliando fatores humanos e tecnológicos (como mapas baseados em visão ou laser). Sob a óptica de sistemas embarcados, o desafio primordial exposto é como os algoritmos de navegação processados internamente competem com o sistema motor pela carga da bateria, demandando um hardware computacional altamente eficiente para que o robô consiga rastrear e completar a limpeza sem esgotar sua autonomia energética precocemente.

#### Artigo 7: Living with a Vacuum Cleaning Robot

| Campo | Informação |
|-------|------------|
| **Autores** | Julia Fink, Valerie Bauwens, F. Kaplan, Pierre Dillenbourg |
| **Revista** | International Journal of Social Robotics |
| **Ano** | 2013 |
| **Link** | [https://link.springer.com/article/10.1007/s12369-013-0190-2](https://link.springer.com/article/10.1007/s12369-013-0190-2) |

**Resumo:** Através de estudos etnográficos de longo prazo, o artigo demonstra como um hardware simples induz interações complexas. Para desenvolvedores de sistemas embarcados, a lição é clara: as luzes, bipes e movimentos da rotina do código C/C++ do microcontrolador geram gatilhos psicológicos que levam ao antropomorfismo; o usuário aceita perdoar falhas lógicas do software de controle ao ponto de limpar o chão previamente para "ajudar" as capacidades perceptuais do robô a funcionarem melhor.

#### Artigo 8: A Low-Cost 3D SLAM System Integration of Autonomous Exploration Based on Fast-ICP Enhanced LiDAR-Inertial Odometry

| Campo | Informação |
|-------|------------|
| **Autores** | Conglin Pang, Liqing Zhou, Xianfeng Huang |
| **Revista** | Remote Sensing (MDPI) |
| **Ano** | 2024 |
| **Link** | [https://www.mdpi.com/2072-4292/16/11/1979/pdf](https://www.mdpi.com/2072-4292/16/11/1979/pdf) |

**Resumo:** Detalha a viabilidade técnica de rodar exploração 3D e SLAM baseado em LiDAR de alta precisão em robôs de arquitetura enxuta e barata. O estudo destaca a importância dos sistemas embarcados na otimização paralela e fusão inercial rápida (Fast-ICP e LIO), provando que é possível superar limites restritos da placa de processamento (single-board computers) executando algoritmos preditivos que outrora exigiam mainframes, mantendo processamento e manobra hábeis e velozes para desvio e roteamento topológico no veículo de forma completamente isolada, contínua e ininterrupta.

---

## 5. Comparativo com Produtos Similares

Os valores de autonomia representam tempos nominais aproximados informados em manuais, páginas técnicas ou análises dos produtos. Na prática, a autonomia varia conforme tipo de piso, estado da bateria, modo de limpeza e nível de sujeira.

| Característica | Roomba 614 (2017) | Roomba 400 (2004) | Roomba 980 (2015) | Neato Botvac D3 (2016) | Ecovacs Deebot N79 (2017) | Xiaomi Mi Robot (2016) |
|----------------|:-----------------:|:-----------------:|:-----------------:|:---------------------:|:------------------------:|:---------------------:|
| Categoria | Linha básica Roomba 600 | Geração Discovery/400 | Linha premium Roomba 900 | Robô conectado com laser | Robô conectado de baixo custo | Robô com mapeamento laser |
| Navegação | iAdapt 1.0 reativa | Reativa/aleatória | iAdapt 2.0 com vSLAM | LaserSmart / SLAM | Smart Motion reativa | LDS + SLAM |
| Sensores principais | Bump, cliff IR e Dirt Detect | Bump, cliff IR e Virtual Wall IR | Câmera, cliff IR, bump e sensor óptico de piso | Laser, bump e cliff | Anti-colisão IR e anti-queda | Laser LDS, ultrassom, acelerômetro e giroscópio |
| Conectividade | Não possui WiFi | Não possui | WiFi | WiFi | WiFi | WiFi |
| App mobile | Não | Não | Sim, iRobot HOME | Sim, Neato App | Sim, ECOVACS App | Sim, Mi Home |
| Mapeamento | Não | Não | Sim, mapa interno/relatório de limpeza | Sim, mapa de limpeza | Não | Sim |
| Retorno automático à base | Sim | Sim, nos modelos Discovery com Home Base | Sim, com recarga e retomada | Sim | Sim | Sim |
| Autonomia nominal | Até ~90 min | ~90 min | Até ~120 min | 60 min | Até ~100 min | 150 min |
| Fonte | [[9]](#ref9) | [[10]](#ref10) | [[11]](#ref11) | [[12]](#ref12) | [[13]](#ref13) | [[14]](#ref14) |

---

## Referências Bibliográficas

<a name="ref1"></a>[1] iRobot Corporation. *Roomba 600 Series Owner's Guide*. Disponível em: https://homesupport.irobot.com

<a name="ref2"></a>[2] iFixit. *iRobot Roomba 630 Teardown*. Disponível em: https://www.ifixit.com/Teardown/iRobot+Roomba+630+Teardown/8438

<a name="ref3"></a>[3] iRobot Corporation. *iRobot Roomba 500 Open Interface (OI) Specification*. Disponível em: https://www.irobot.com/

<a name="ref4"></a>[4] Brooks, R.A. *A robust layered control system for a mobile robot*. IEEE Journal on Robotics and Automation, v. 2, n. 1, p. 14-23, 1986. Disponível em: https://ieeexplore.ieee.org/document/1087032

<a name="ref5"></a>[5] Borenstein, J.; Feng, L. *Measurement and correction of systematic odometry errors in mobile robots*. IEEE Transactions on Robotics and Automation, v. 12, n. 6, p. 869-880, 1996. Disponível em: https://ieeexplore.ieee.org/document/544770

[6] Jayalakshmi KP, Nair VG, Sathish D. *A Comprehensive Survey on Coverage Path Planning for Mobile Robots in Dynamic Environments*. IEEE Access, v. 13, p. 60158-60185, 2025. DOI: 10.1109/ACCESS.2025.3556446

[7] Niu X, Wu Y, Kuang J. *Wheel-INS: A Wheel-Mounted MEMS IMU-Based Dead Reckoning System*. IEEE Transactions on Vehicular Technology, v. 70, p. 9814-9825, 2021. DOI: 10.1109/TVT.2021.3107632

[8] Papagianopoulos, I.; De Mey, G.; Kos, A.; Wiecek, B.; Chatziathasiou, V. *Obstacle Detection in Infrared Navigation for Blind People and Mobile Robots*. Sensors, v. 23, n. 16, p. 7198, 2023. Disponível em: https://doi.org/10.3390/s23167198

<a name="ref9"></a>[9] iRobot Corporation. *Roomba 600 Series Owner's Guide / iRobot Roomba 600 specifications*. Disponível em: https://www.manua.ls/irobot/roomba-600/manual

<a name="ref10"></a>[10] iRobot Corporation. *Roomba Discovery/400 Series Owner's Manual / iRobot Roomba 400 specifications*. Disponível em: https://www.manua.ls/irobot/roomba-400/manual

<a name="ref11"></a>[11] iRobot Corporation. *Roomba 900 Series Owner's Guide / iRobot Roomba 980 specifications*. Disponível em: https://www.manua.ls/irobot/roomba-980/manual

<a name="ref12"></a>[12] Neato Robotics. *Botvac D3 Connected User Manual / specifications*. Disponível em: https://www.manua.ls/neato-robotics/botvac-d3-connected/manual

<a name="ref13"></a>[13] ECOVACS. *DEEBOT N79S User Manual and specifications*, utilizado como referência técnica para a família N79/N79S. Disponível em: https://www.manua.ls/ecovacs/deebot-n79s/manual

<a name="ref14"></a>[14] Xiaomi. *Mi Robot Vacuum User Manual / specifications*. Disponível em: https://www.manua.ls/xiaomi/mi-robot-vacuum/manual

[15] Salwa, M.; Krzysztofik, I. *Influence of Control System Architecture on Mobile Robot Stability and Performance*. Sensors, v. 25, n. 23, p. 7353, 2025. Disponível em: https://www.mdpi.com/1424-8220/25/23/7353/pdf

[16] Cheng, R. S.; Hong, W. J.; Li, J. L.; Lin, K. W. *Indoor Positioning and Path Planning Platform for iRobot Create 2 Sweeping Robot*. Advances in Science, Technology and Engineering Systems Journal, v. 4, n. 3, p. 198–206, 2019. Disponível em: https://www.astesj.com/publications/ASTESJ_040327.pdf

[17] Vaussard, F.; Fink, J.; Bauwens, V.; Rétornaz, P.; Hamel, D.; Dillenbourg, P.; Mondada, F. *Lessons learned from robotic vacuum cleaners entering the home ecosystem*. Robotics and Autonomous Systems, v. 62, n. 3, p. 376–391, 2014. Disponível em: https://doi.org/10.1016/j.robot.2013.09.014

[18] Fink, J.; Bauwens, V.; Kaplan, F.; Dillenbourg, P. *Living with a Vacuum Cleaning Robot*. International Journal of Social Robotics, v. 5, n. 3, p. 389–408, 2013. Disponível em: https://link.springer.com/article/10.1007/s12369-013-0190-2

[19] Pang, C.; Zhou, L.; Huang, X. *A Low-Cost 3D SLAM System Integration of Autonomous Exploration Based on Fast-ICP Enhanced LiDAR-Inertial Odometry*. Remote Sensing, v. 16, n. 11, p. 1979, 2024. Disponível em: https://www.mdpi.com/2072-4292/16/11/1979/pdf

---

## Histórico de Versões

| Versão | Data | Autor | Descrição |
|--------|------|-------|-----------|
| 1.0 | 17/06/2026 | Maykon Soares | Seções 1 e 2 completas, artigos 1 e 2 com dados e links, diagramas Mermaid, tabela de componentes e referências iniciais |
| 1.1 | 19/06/2026 | Millena Queiroz | Seções 3 e 5 completas, com dados e links, diagramas Mermaid, tabela de componentes e referências |
| 1.2 | 30/06/2026 | Vinicius Alves | Artigos 3 a 8 da seção 4 preenchidos com dados e resumos relacionados ao Roomba e referências bibliográficas adicionadas |
