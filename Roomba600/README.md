# iRobot Roomba 600: Estudo de Sistema Embarcado

**Disciplina:** Fundamentos de Sistemas Embarcados 2026/1  
**Repositório:** Fork de [fse_fga/trabalhos-2026_1/trabalho-2-2026-1](https://gitlab.com/fse_fga/trabalhos-2026_1/trabalho-2-2026-1)

## Integrantes

| Nome Completo | Matrícula |
|---------------|-----------|
| Maykon Júnio dos Santos Soares | 211030863 |
| Millena de Abreu Queiroz | 202046283 |
| Mateus Cavalcante de Sousa | 222006991 |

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

Uma versão simplificada das funcionalidades do Roomba 600 poderia ser implementada com uma ESP32 executando firmware baseado em ESP-IDF. A ESP32 atuaria como unidade central de controle, fazendo a leitura dos sensores, executando a lógica de navegação, controlando os motores por PWM e transmitindo dados de estado por WiFi para monitoramento remoto.

Os sensores infravermelhos de queda (*cliff*) e de parede poderiam ser implementados com sensores analógicos como o GP2Y0A21, conectados às entradas ADC da ESP32. Para a detecção de borda, também poderia ser utilizado um sensor reflexivo de menor alcance, como o TCRT5000, posicionado na parte inferior do robô. O firmware faria a leitura periódica desses sensores e compararia os valores com limiares calibrados para identificar parede próxima, ausência de piso ou mudança brusca de distância.

A detecção de colisão frontal poderia ser feita com chaves mecânicas ligadas a GPIOs da ESP32, usando resistores de *pull-up* ou *pull-down*. No ESP-IDF, esses sinais poderiam ser tratados por interrupções ou leitura periódica, com filtragem por *debounce* para evitar múltiplas detecções causadas pela vibração mecânica do contato.

A odometria seria estimada por encoders incrementais instalados nas rodas. Os pulsos dos encoders poderiam ser lidos por GPIOs com interrupção ou pelo periférico PCNT (*Pulse Counter*) da ESP32. Com a contagem de pulsos das rodas esquerda e direita, o firmware poderia estimar deslocamento, velocidade e rotação do robô por meio do modelo cinemático diferencial.

O acionamento dos motores de tração e dos motores auxiliares de limpeza poderia ser feito com um driver L298N ou TB6612. A ESP32 geraria sinais PWM pelo periférico LEDC ou MCPWM para controlar a velocidade, enquanto GPIOs digitais definiriam o sentido de rotação. O TB6612 é mais adequado para uma versão alimentada por bateria, pois possui maior eficiência e menor queda de tensão que o L298N.

A detecção da base de recarga poderia ser aproximada com um receptor infravermelho TSOP, capaz de identificar sinais modulados emitidos pelo *dock*. A ESP32 poderia usar GPIO ou o periférico RMT para medir o sinal recebido e determinar a direção aproximada da base durante uma rotina de retorno.

Para conectividade, o WiFi nativo da ESP32 permitiria enviar telemetria do robô, como nível de bateria, estado dos sensores, velocidade dos motores e modo de operação. Essa comunicação poderia ser implementada com HTTP, WebSocket ou MQTT, permitindo um painel remoto simples para acompanhamento e comandos básicos.

**Componentes propostos:**

| Funcionalidade Original | Componente Original | Equivalente ESP32 |
|------------------------|--------------------|--------------------|
| Detecção de queda/borda | Sensor IR cliff x4 | GP2Y0A21 / TCRT5000 |
| Detecção de colisão | Bump sensor x2 | Chave mecânica + GPIO |
| Odometria | Encoders de roda | Encoder incremental |
| Detecção de parede | Sensor IR lateral | GP2Y0A21 |
| Locomoção | Motor DC + redutor | Motor DC + L298N / TB6612 |
| Limpeza | Motor escova + ventilador | Motor DC |
| Base de recarga | Receptor IR dock | Receptor TSOP |
| Conectividade | Serial OI (UART) | WiFi / BLE nativo ESP32 |

### 3.2 Diagrama de Blocos

O diagrama de blocos abaixo representa a arquitetura conceitual proposta para a reprodução simplificada do sistema com ESP32.

```mermaid
graph TD
    SENS_CLIFF["Cliff IR x4"]
    SENS_BUMP["Bump x2"]
    SENS_WALL["IR Parede"]
    SENS_ENC["Encoders x2"]
    SENS_DOCK["Receptor IR Dock"]

    ESP32["ESP32\nESP-IDF"]

    WIFI["WiFi / BLE"]
    DASH["Dashboard\nMonitoramento Remoto"]

    DRV["Motor Driver\nL298N / TB6612"]
    ML["Motor\nEsquerdo"]
    MR["Motor\nDireito"]
    MB["Motor\nEscova"]

    SENS_CLIFF --> ESP32
    SENS_BUMP --> ESP32
    SENS_WALL --> ESP32
    SENS_ENC --> ESP32
    SENS_DOCK --> ESP32

    ESP32 --> WIFI
    WIFI --> DASH

    ESP32 --> DRV
    DRV --> ML
    DRV --> MR
    DRV --> MB
```

### 3.3 Limitações e Desafios Esperados

- O algoritmo de cobertura precisaria ser implementado do zero. O Roomba 600 utiliza uma estratégia proprietária de navegação reativa, e a reprodução com ESP32 exigiria desenvolver a lógica de desvio de obstáculos, retorno à área não coberta e decisão de encerramento da limpeza.
- A integração mecânica está fora do escopo do estudo. A montagem real exigiria projeto de chassi, posicionamento dos sensores, fixação dos motores, rodas, escovas, reservatório de poeira e distribuição adequada de peso.
- Não há um sensor de sujeira equivalente direto na proposta. O Roomba original possui sensores dedicados para detecção de sujeira, enquanto a reprodução com ESP32 dependeria apenas de tempo de limpeza, padrões de movimento ou sensores adicionais.
- Sensores como o GP2Y0A21 exigem calibração e podem sofrer interferência de cor, refletividade e iluminação do ambiente. Para detecção de queda, sensores reflexivos de curto alcance podem ser mais adequados que sensores de distância lateral.
- O driver L298N é simples e comum em protótipos, mas apresenta baixa eficiência e queda de tensão significativa. Para operação com bateria, o TB6612 tende a ser uma opção mais eficiente.
- O sistema de recarga automática não seria totalmente reproduzido apenas com o receptor TSOP. Seriam necessários circuito de carga, contatos mecânicos, proteção da bateria e controle seguro do processo de acoplamento ao *dock*.
- A reprodução das funções de limpeza é limitada. Motores de escova e ventilador podem ser acionados pela ESP32, mas a eficiência de sucção, filtragem e coleta de poeira depende fortemente do projeto mecânico e aerodinâmico.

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

#### Artigo 3: `<Título>`

| Campo | Informação |
|-------|------------|
| **Autores** | `<preencher>` |
| **Revista** | `<preencher>` |
| **Ano** | `<preencher>` |
| **Link** | `<preencher>` |

**Resumo:** `<preencher>`

#### Artigo 4: `<Título>`

| Campo | Informação |
|-------|------------|
| **Autores** | `<preencher>` |
| **Revista** | `<preencher>` |
| **Ano** | `<preencher>` |
| **Link** | `<preencher>` |

**Resumo:** `<preencher>`

### 4.2 Artigos sobre Aplicação / Uso do Produto

#### Artigo 5: `<Título>`

| Campo | Informação |
|-------|------------|
| **Autores** | `<preencher>` |
| **Revista** | `<preencher>` |
| **Ano** | `<preencher>` |
| **Link** | `<preencher>` |

**Resumo:** `<preencher>`

#### Artigo 6: `<Título>`

| Campo | Informação |
|-------|------------|
| **Autores** | `<preencher>` |
| **Revista** | `<preencher>` |
| **Ano** | `<preencher>` |
| **Link** | `<preencher>` |

**Resumo:** `<preencher>`

#### Artigo 7: `<Título>`

| Campo | Informação |
|-------|------------|
| **Autores** | `<preencher>` |
| **Revista** | `<preencher>` |
| **Ano** | `<preencher>` |
| **Link** | `<preencher>` |

**Resumo:** `<preencher>`

#### Artigo 8: `<Título>`

| Campo | Informação |
|-------|------------|
| **Autores** | `<preencher>` |
| **Revista** | `<preencher>` |
| **Ano** | `<preencher>` |
| **Link** | `<preencher>` |

**Resumo:** `<preencher>`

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

[8] `<completar com artigos 3-8>`

<a name="ref9"></a>[9] iRobot Corporation. *Roomba 600 Series Owner's Guide / iRobot Roomba 600 specifications*. Disponível em: https://www.manua.ls/irobot/roomba-600/manual

<a name="ref10"></a>[10] iRobot Corporation. *Roomba Discovery/400 Series Owner's Manual / iRobot Roomba 400 specifications*. Disponível em: https://www.manua.ls/irobot/roomba-400/manual

<a name="ref11"></a>[11] iRobot Corporation. *Roomba 900 Series Owner's Guide / iRobot Roomba 980 specifications*. Disponível em: https://www.manua.ls/irobot/roomba-980/manual

<a name="ref12"></a>[12] Neato Robotics. *Botvac D3 Connected User Manual / specifications*. Disponível em: https://www.manua.ls/neato-robotics/botvac-d3-connected/manual

<a name="ref13"></a>[13] ECOVACS. *DEEBOT N79S User Manual and specifications*, utilizado como referência técnica para a família N79/N79S. Disponível em: https://www.manua.ls/ecovacs/deebot-n79s/manual

<a name="ref14"></a>[14] Xiaomi. *Mi Robot Vacuum User Manual / specifications*. Disponível em: https://www.manua.ls/xiaomi/mi-robot-vacuum/manual

---

## Histórico de Versões

| Versão | Data | Autor | Descrição |
|--------|------|-------|-----------|
| 1.0 | 17/06/2026 | Maykon Soares | Seções 1 e 2 completas, artigos 1 e 2 com dados e links, diagramas Mermaid, tabela de componentes e referências iniciais |
| 1.1 | 19/06/2026 | Millena Queiroz | Seções 3 e 5 completas, com dados e links, diagramas Mermaid, tabela de componentes e referências |
