# Roomba 600 — Protótipo com ESP32

> Reprodução parcial do iRobot Roomba 600 (ver relatório teórico em [`../README.md`](../README.md)) usando ESP32, ESP-IDF puro e FreeRTOS.

## Participantes do Grupo

| Matrícula | Nome completo |
|-----------|---------------|
| 211030863 | Maykon Júnio dos Santos Soares |
| 202046283 | Millena de Abreu Queiroz |
| 222006991 | Mateus Cavalcante de Sousa |

---

## 1. Descrição do Produto

O Roomba 600 é um aspirador robô autônomo que combina sensoriamento reativo (detecção de obstáculos, quedas/bordas, paredes) com locomoção diferencial para cobrir o ambiente sem supervisão (descrição completa em [`../README.md`](../README.md)).

Como não há motores nem chassi físico neste protótipo, a parte reproduzida aqui é o **subsistema de sensoriamento e reação** do Roomba: detecção de obstáculo (equivalente ao *bump sensor*) e detecção de inclinação/vibração (sensor tipo KY-020, representando o esforço extra que o robô real teria ao subir uma rampa/soleira), com indicação visual local (LEDs + seta de direção em um display OLED), um **painel de controle web hospedado na própria ESP32** (start/stop, agendamento, mapa de cobertura simulado, histórico) e telemetria/comandos remotos via WiFi/MQTT para um dashboard no Thingsboard — dois canais wireless complementares.

**Funcionalidades implementadas:**
- Leitura contínua de um sensor de obstáculo (IR-08H) e um sensor de inclinação/vibração.
- Indicação local do estado via 2 LEDs RGB e uma seta de direção em um display OLED, com prioridade de reação: **evitar colisão é mais crítico do que o esforço extra de uma subida**, então o estado de obstáculo sempre prevalece sobre o de inclinação. Cada detecção dispara uma **manobra completa e visível** (segurada por ~1,5s mesmo que o pulso do sensor tenha sido breve), não só um piscar instantâneo — ver seção 2.1. O firmware detecta sozinho se o OLED está fisicamente conectado (sonda o barramento I²C no boot, com novas tentativas se falhar) e continua funcionando só com os LEDs se não estiver.
- **Painel de controle web local** (servido pela própria ESP32, sem depender de internet): start/stop, agendamento diário de limpeza, mapa de cobertura simulado e histórico de eventos — ver seção 3.2.
- Publicação de telemetria (estado dos sensores) e atributos (versão do firmware) no Thingsboard via MQTT.
- Recebimento de comando remoto (RPC) `identify`, que faz o dispositivo piscar os LEDs e mostrar uma mensagem no OLED — prova de que o canal de comando bidirecional (Web → ESP32 → resposta) funciona.
- Cadastro de credenciais WiFi pela rede, sem recompilar o firmware (ver seção 4.2).

**O que não foi reproduzido:** locomoção real (motores/chassi), limpeza (escovas/vácuo), odometria por encoders real, retorno à base de recarga físico, sensor de queda/precipício real e o algoritmo de cobertura iAdapt — fora do escopo deste protótipo de sensoriamento. O mapa de cobertura e a bateria do painel web são **simulados** (ver seção 3.2), não posição/energia reais.

## 2. Arquitetura da Solução

```mermaid
graph TD
    subgraph ESP32["ESP32 (ESP-IDF + FreeRTOS)"]
        SENS["sensors_task"]
        ACT["actuators_task"]
        NET["network_task"]
        SIM["robot_sim_task\n(mapa simulado + bateria + agenda)"]
        WEB["web_ui\n(esp_http_server, modo STA)"]
        STATE[["robot_state_t\n(mutex)"]]
        QS[["state_queue"]]
        QC[["command_queue"]]
    end

    IR["IR-08H\n(obstáculo)"] --> SENS
    TILT["Sensor de inclinação/vibração"] --> SENS
    SENS -->|"protege com mutex"| STATE
    SENS -->|"notifica mudança"| QS
    QS --> ACT
    STATE -->|"le a cada 2s"| NET
    STATE -->|"le a cada tick"| SIM
    ACT --> LED1["LED RGB 1\n(obstáculo)"]
    ACT --> LED2["LED RGB 2\n(inclinação)"]
    ACT --> OLED["OLED I2C\n(seta de direção)"]

    SIM --> WEB
    NAVEGADOR["Navegador\n(celular/PC na mesma rede)"] <-->|"HTTP polling 1s"| WEB

    NET <-->|"WiFi + MQTT"| BROKER["Broker MQTT"]
    BROKER <--> TB["Thingsboard\n(tb.fse.lappis.rocks)"]
    TB --> DASH["Dashboard web"]
    DASH -->|"RPC: identify"| BROKER
    BROKER -->|"comando"| QC
    QC --> ACT
```

### 2.1. Estrutura FreeRTOS

**Tasks:**

| Task | Responsabilidade | Prioridade |
|---|---|---|
| `sensors_task` | Lê os GPIOs do IR-08H e do sensor de inclinação a cada 50ms e atualiza o estado compartilhado — tanto o valor instantâneo quanto uma versão "de manobra" (segurada por ~1,5s após qualquer detecção, mesmo breve). | 5 |
| `actuators_task` | Consome o estado dos sensores e comandos remotos; controla os LEDs (PWM via `ledc`) e a seta no OLED. | 5 |
| `network_task` (+ `telemetry_task`) | Mantém a conexão MQTT com o Thingsboard, publica telemetria a cada 2s e trata comandos RPC recebidos. | 4 |
| `robot_sim_task` | A cada ~1,5s: avança o robô virtual no mapa simulado reagindo aos sensores, atualiza a bateria simulada e chama `scheduler_tick()` (que só age de fato uma vez por minuto). | 4 |
| `web_ui` (task interna do `esp_http_server`) | Atende as requisições HTTP do painel de controle local (`GET /`, `/api/state`, `POST /api/control`, `POST /api/schedule`). | padrão do `esp_http_server` |

**Mecanismos de sincronização:**
- **Mutex** (`app_state.c`): protege a struct `robot_state_t` (estado dos dois sensores), lida/escrita por `sensors_task`, `actuators_task` (indiretamente, via fila), `network_task` e `robot_sim_task`.
- **Fila `state_queue`** (tamanho 1, `xQueueOverwrite`): `sensors_task` publica o novo estado só quando ele muda; único consumidor é `actuators_task`, que assim redesenha o OLED/LEDs de forma orientada a evento em vez de ficar em polling.
- **Fila `command_queue`**: o callback de evento MQTT (rodando no contexto da task interna do `esp-mqtt`) enfileira comandos RPC (ex.: `identify`) nela; `actuators_task` drena essa fila sem bloquear a cada iteração do seu loop, evitando que o callback MQTT mexa direto nos periféricos.
- **Mutex** (`robot_sim.c`): protege o estado do robô virtual (posição no mapa, bateria, histórico), lido/escrito por `robot_sim_task` e pelos handlers HTTP de `web_ui.c` (que rodam na task do `esp_http_server`, um contexto diferente).
- **Mutex** (`scheduler.c`): protege a configuração de agendamento (lida pelos handlers HTTP e por `robot_sim_task` via `scheduler_tick()`).

Cada fila tem exatamente um único consumidor — evita o problema clássico de duas tasks disputando o mesmo item de uma fila compartilhada. `robot_sim_task` **não** é um segundo consumidor de `state_queue`: ele lê o estado dos sensores chamando `app_state_get()` diretamente (mesmo padrão que `network_task` já usa para telemetria), não pela fila.

**Comunicação entre tasks:** `sensors_task → actuators_task` (via `state_queue`), `sensors_task → network_task/robot_sim_task` (via `app_state_get()` sob mutex), e `web_ui` (task do `esp_http_server`) `↔ robot_sim_task/scheduler` (via os mutexes de `robot_sim.c`/`scheduler.c`) — nenhuma task acessa periféricos de outra diretamente.

### 2.2. Sensores e Atuadores (Entradas e Saídas)

| Componente | Tipo (Entrada/Saída) | Pino(s) ESP32 | Função no produto |
|---|---|---|---|
| Sensor IR-08H | Entrada (Digital) | D4 (`GPIO4`) | Detecção de obstáculo (equivalente ao *bump sensor*) |
| Sensor de inclinação/vibração (tipo KY-020) | Entrada (Digital, pull-up interno) | D33 (`GPIO33`) | Detecção de inclinação/vibração (esforço extra, ex. subida de soleira/rampa) |
| LED RGB 1 | Saída (PWM) | R=D13, G=D14, B=D16 | Indicador de obstáculo (acende branco) |
| LED RGB 2 | Saída (PWM) | R=D17, G=D18, B=D19 | Indicador de inclinação (acende âmbar) |
| Display OLED SSD1306 128x64 (I2C) | Saída | SDA=D21, SCL=D22 | Seta de direção (reto / desvio / parada) |

Observações de fiação:
- Os dois LEDs são catodo comum: o pino `-` de cada módulo vai no GND da ESP32.
- Sensores e OLED: alimentação em 3V3, GND em GND.
- **O pino EN do IR-08H não deve ser conectado a nada** (deixar flutuando). Em testes anteriores com esta mesma placa, ligar EN em 3V3 causou consumo excessivo de corrente e reinicializações por brownout na ESP32.

## 3. Comunicação Wireless

O dispositivo usa **WiFi** (modo estação) como único meio de conectividade. As credenciais de rede não ficam fixas no código: são cadastradas pelo usuário via um formulário web servido pela própria ESP32 (ver seção 4.2), e persistidas na memória não-volátil (NVS).

### 3.1. Integração com Thingsboard / MQTT

- **Telemetria** (`v1/devices/me/telemetry`, a cada 2s): `{"obstacle": bool, "tilt": bool}` — estado atual dos dois sensores.
- **Atributos** (`v1/devices/me/attributes`, uma vez ao conectar): `{"firmware_version": "1.0", "board": "esp32-roomba600"}`.
- **RPC (comandos remotos)**: o dispositivo assina `v1/devices/me/rpc/request/+`. Comando disponível:
  - `identify` — pisca os dois LEDs e mostra "OI!" no OLED por ~2s. Serve como prova de comando bidirecional Web → ESP32, já que o protótipo não tem atuadores de locomoção para comandar remotamente.
  - A resposta é publicada em `v1/devices/me/rpc/response/$request_id` com `{"status":"ok"}`.

**Sugestão de dashboard no Thingsboard:** dois indicadores de estado booleano (obstacle/tilt) ligados à telemetria, e um widget de botão RPC chamando o método `identify` sem parâmetros.

### 3.2. Painel de Controle Local (ESP32)

Além do Thingsboard, a própria ESP32 hospeda um segundo canal wireless: um painel de controle web servido diretamente por ela (`esp_http_server` em modo STA), acessível por qualquer navegador na mesma rede WiFi, sem depender de internet ou de nenhum serviço externo. O IP aparece no log serial (`idf.py monitor`) logo após a mensagem `Conectado ao WiFi.`.

**⚠️ Importante — o mapa é simulado:** este protótipo não tem motores nem encoders, então não existe posição real do robô para mostrar. O "mapa de cobertura" e a "bateria" do painel são uma simulação em software (um robô virtual que anda numa grade 10×10 reagindo aos mesmos sensores físicos), pensada para visualizar de forma honesta os estados de start/stop/agendamento — não é GPS nem odometria real. O painel deixa esse aviso visível na própria página.

**Endpoints:**

| Rota | Método | Função |
|---|---|---|
| `/` | GET | Página HTML/CSS/JS do painel (autocontida, sem dependências externas) |
| `/api/state` | GET | JSON com sensores, estado start/stop, bateria simulada, mapa (grade 10×10 em texto), histórico e configuração de agendamento |
| `/api/control` | POST | Corpo `{"action":"start"}` ou `{"action":"stop"}` |
| `/api/schedule` | POST | Corpo `{"enabled":bool,"start":"HH:MM","stop":"HH:MM"}` — persiste na NVS |

**Comportamento da simulação** (`robot_sim_task`, a cada ~1,5s): enquanto "rodando", o robô virtual avança uma célula da grade; se o sensor de obstáculo estiver em manobra, vira em vez de avançar (obstáculo tem prioridade); se o sensor de inclinação estiver em manobra, continua avançando na mesma direção mas gasta bateria no dobro da taxa normal (representando o esforço extra); a bateria simulada desce enquanto rodando e sobe (recarrega) enquanto parado, e para automaticamente se chegar a zero. O histórico guarda os últimos eventos (start, stop, obstáculo, inclinação, agendamento, bateria zerada) com hora real (depois que o relógio sincroniza via SNTP) ou segundos desde o boot (antes disso).

**Agendamento:** um horário diário de início e um de fim, configurado pelo painel e persistido na NVS (sobrevive a reboot). `scheduler_tick()` compara a hora atual (sincronizada via SNTP, `pool.ntp.org`) com o horário configurado uma vez por minuto e dispara start/stop automaticamente.

## 4. Como Compilar e Executar

### 4.1. Pré-requisitos

- ESP-IDF v5.x ([guia de instalação](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/get-started/index.html))
- Hardware: ESP32 DevKit, 2x LED RGB catodo comum, display OLED I2C SSD1306 128x64, sensor IR-08H, sensor de inclinação/vibração tipo KY-020 (ver pinagem na seção 2.2)
- Conta em [tb.fse.lappis.rocks](https://tb.fse.lappis.rocks) (ver seção 4.4)

### 4.2. Configuração

```bash
idf.py menuconfig
```

Em **"Roomba600 Configuration"**, preencha:

| Opção | Descrição |
|---|---|
| `THINGSBOARD_MQTT_URI` | Endereço do broker MQTT (default `mqtt://tb.fse.lappis.rocks:1883`) |
| `THINGSBOARD_ACCESS_TOKEN` | Access Token do device criado no Thingsboard (obrigatório — ver 4.4) |
| `WIFI_PROVISIONING_AP_SSID` / `WIFI_PROVISIONING_AP_PASSWORD` | Nome/senha da rede WiFi que a ESP32 cria para receber a configuração |

**Credenciais da rede WiFi de casa/laboratório não são configuradas aqui** — isso é feito depois de gravar o firmware, pela rede (veja abaixo).

### 4.3. Compilação e Gravação

```bash
idf.py set-target esp32
idf.py build
idf.py -p <PORTA> flash monitor
```

**Cadastro das credenciais WiFi (primeira vez ou troca de rede):**
1. Ao ligar sem credenciais salvas, a ESP32 cria a rede definida em `WIFI_PROVISIONING_AP_SSID` (default `Roomba600-Setup`).
2. Conecte um celular/PC nessa rede e abra `http://192.168.4.1` no navegador.
3. Preencha o SSID e a senha da rede WiFi real e envie o formulário.
4. A ESP32 salva as credenciais na NVS e reinicia sozinha, já conectando na rede informada.
5. Para trocar de rede depois, basta apagar a flash (`idf.py erase-flash`) ou implementar um botão de reset de credenciais — não incluído nesta versão.

### 4.4. Configuração do Thingsboard

1. Acesse [tb.fse.lappis.rocks](https://tb.fse.lappis.rocks) e crie/entre com sua conta.
2. Vá em **Devices** → **+ Add new device**, dê um nome (ex.: `roomba600-esp32`).
3. Abra o device criado, confirme que o **Transport Type** é **MQTT** (padrão).
4. Clique em **"Manage credentials"** (ou "Device credentials") e copie o **Access Token**.
5. Cole esse token em `THINGSBOARD_ACCESS_TOKEN` no `idf.py menuconfig` (seção 4.2) e recompile/regrave.
6. (Opcional) Monte um dashboard novo com widgets de telemetria (`obstacle`, `tilt`) e um botão RPC para o método `identify`, conforme sugerido na seção 3.1.

## 5. Estrutura do Código

```
firmware/
├── CMakeLists.txt
├── sdkconfig.defaults
├── main/
│   ├── CMakeLists.txt
│   ├── idf_component.yml       # dependência do componente ssd1306 (via component manager)
│   ├── Kconfig.projbuild       # opções de menuconfig (Thingsboard, SoftAP de provisionamento)
│   ├── main.c                  # app_main: inicializa NVS/estado, cria as tasks
│   ├── app_state.h/.c          # estado compartilhado (mutex) + filas (state_queue, command_queue)
│   ├── sensors_task.h/.c       # leitura dos sensores de obstáculo e inclinação/vibração
│   ├── actuators_task.h/.c     # LEDs RGB (ledc/PWM) + seta de direção no OLED
│   ├── wifi_provisioning.h/.c  # NVS + SoftAP + servidor HTTP de configuração WiFi
│   ├── network_task.h/.c       # cliente MQTT, telemetria, atributos e RPC do Thingsboard
│   ├── robot_sim.h/.c          # robô virtual: mapa simulado, bateria, histórico
│   ├── scheduler.h/.c          # agendamento diário (NVS) + sincronização de hora (SNTP)
│   └── web_ui.h/.c             # servidor HTTP do painel de controle local (modo STA)
└── managed_components/         # baixado automaticamente pelo component manager (git-ignored)
    └── ssd1306/                # https://github.com/nopnop2002/esp-idf-ssd1306
```

## 6. Vídeo de Demonstração

Inclua o link para o vídeo (máx. 15 min) demonstrando todo o funcionamento do sistema: interação com as entradas, resposta das saídas e a comunicação Wireless/Thingsboard.

🔗 **Link do vídeo:** [adicionar link aqui]

## 7. Referências

- [ESP-IDF Programming Guide](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/)
- [ESP-IDF — FreeRTOS](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/system/freertos.html)
- [esp-idf-ssd1306 (nopnop2002)](https://github.com/nopnop2002/esp-idf-ssd1306) — driver do display OLED, recomendado na [Lista de Sensores](../../Lista_de_Sensores.md) da disciplina
- [esp-mqtt (componente MQTT do ESP-IDF)](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/protocols/mqtt.html)
- [ThingsBoard MQTT API reference](https://thingsboard.io/docs/reference/mqtt-api/)
- [cJSON (componente `json` do ESP-IDF)](https://github.com/DaveGamble/cJSON)
- [esp_http_server (componente do ESP-IDF)](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/protocols/esp_http_server.html) — servidor HTTP usado tanto no provisionamento WiFi quanto no painel de controle local
- [SNTP no ESP-IDF (`esp_netif_sntp`)](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/protocols/sntp.html) — sincronização de hora usada pelo agendamento
