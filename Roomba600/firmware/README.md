# Firmware — Protótipo ESP32

Protótipo funcional em ESP32 (PlatformIO, framework Arduino) que reproduz de forma simplificada o comportamento reativo de sensoriamento e locomoção do Roomba 600 descrito na seção 3 do trabalho. Como não há motores nem chassi físico no protótipo, o comportamento dos dois motores de tração (esquerdo e direito) é representado visualmente por LEDs RGB, cuja cor indica a "velocidade" simulada de cada roda.

## Hardware necessário

- 1x ESP32 DevKit (qualquer variante genérica, 30 pinos)
- 4x módulo de LED RGB catodo comum (já com resistor limitador embutido no módulo)
- 1x sensor de obstáculo infravermelho IR-08H
- 1x sensor de inclinação/vibração KY-020

## Pinagem

| Componente | Sinal | Pino ESP32 |
|---|---|---|
| LED 1 — indicador de obstáculo | R / G / B | D13 / D14 / D16 |
| LED 2 — indicador de inclinação | R / G / B | D17 / D18 / D19 |
| LED 3 — motor direito (simulado) | R / G / B | D21 / D22 / D23 |
| LED 4 — motor esquerdo (simulado) | R / G / B | D25 / D26 / D27 |
| Sensor de obstáculo (IR-08H) | OUT | D4 |
| Sensor de inclinação (KY-020) | S | D33 |

Observações de fiação:
- Todos os LEDs são catodo comum: o pino `-` de cada módulo vai no GND da ESP32.
- Os dois sensores: VCC em 3V3, GND em GND.
- O pino **EN do IR-08H não deve ser conectado a nada** (deixar flutuando). Ligá-lo em 3V3 coloca o módulo em um estado de consumo excessivo de corrente e causa reinicializações por brownout na ESP32.
- Ambos os sensores são ativos em nível baixo: `digitalRead` retorna `0` quando o evento (obstáculo ou inclinação) está sendo detectado.

## Como o código funciona

O firmware roda um laço principal (`loop()`) que a cada ~20ms:

1. Lê os dois sensores digitais (obstáculo e inclinação).
2. Define uma "velocidade alvo" (0.0 a 1.0) para o motor direito e para o motor esquerdo, de acordo com o estado dos sensores (regras de comportamento abaixo).
3. Aproxima os valores atuais (brilho dos LEDs indicadores e velocidade dos motores simulados) dos valores alvo por interpolação linear (`smoothTo`), em vez de aplicar o valor final de uma vez. Isso é o que produz o efeito de transição suave/gradual em vez de LEDs "piscando" abruptamente.
4. Converte a velocidade de cada motor em uma cor, através da função `speedToColor`: velocidade baixa tende ao verde, velocidade alta tende ao vermelho, passando por amarelo no meio do caminho — como uma escala de "calor".
5. Escreve os valores de PWM (via `ledcWrite`) em cada um dos 12 canais (3 por LED x 4 LEDs).

### Regras de comportamento

| Situação | Comportamento |
|---|---|
| Nenhum sensor ativo | LED 1 e LED 2 apagados. LED 3 e LED 4 na "velocidade de cruzeiro" (mesma cor, valor intermediário) — o robô anda reto. |
| Obstáculo detectado | LED 1 acende (branco). Simula uma meia-volta: o motor direito (LED 3) acelera ao máximo (vermelho) e o motor esquerdo (LED 4) quase para (verde), fazendo o robô girar no próprio eixo para se desviar. |
| Inclinação detectada | LED 2 acende (magenta). Simula uma subida de rampa: os dois motores (LED 3 e LED 4) aceleram juntos ao máximo (vermelho), como se o robô precisasse de mais força para vencer a inclinação. |
| Obstáculo e inclinação ao mesmo tempo | O comportamento de obstáculo tem prioridade (evitar colisão é tratado como mais urgente). |

### Conectividade WiFi / OTA

A ESP32 cria sua própria rede WiFi (modo Access Point) ao iniciar, em vez de se conectar a uma rede existente. Isso permite reprogramar a placa remotamente, sem precisar do cabo USB de dados (só energia).

| Parâmetro | Valor |
|---|---|
| SSID | `ESP32-Robo` |
| Senha | `robo12345` |
| IP da placa | `192.168.4.1` (fixo, padrão do modo AP) |
| Hostname OTA | `esp32-robo` |
| Senha de atualização OTA | nenhuma (não configurada) |

Para gravar um firmware novo por WiFi: conecte o computador na rede `ESP32-Robo` e rode o comando de upload OTA (abaixo). Não há autenticação na atualização OTA — qualquer dispositivo conectado nessa rede pode enviar firmware novo para a placa.

## Compilar e gravar

Este é um projeto [PlatformIO](https://platformio.org/).

```bash
# primeira gravação (ou sempre que preferir cabo), via USB
pio run -e esp32dev --target upload

# gravações seguintes, via WiFi (conecte antes na rede ESP32-Robo)
pio run -e esp32dev_ota --target upload

# acompanhar os logs pela porta serial (só funciona com USB conectado)
pio device monitor -b 115200
```

## O que esperar ao ligar

1. Ao energizar, a ESP32 cria a rede `ESP32-Robo` e imprime o IP na serial.
2. Com nenhum sensor ativo, LED 3 e LED 4 ficam acesos numa cor intermediária (entre verde e amarelo), parados na mesma cor — representando o robô andando reto em velocidade de cruzeiro.
3. Ao aproximar um objeto do sensor IR-08H: LED 1 acende em branco, e os LEDs 3/4 divergem de cor gradualmente (um para vermelho, outro para verde), simulando a curva de desvio.
4. Ao inclinar/vibrar o sensor KY-020: LED 2 acende em magenta, e LED 3/4 sobem juntos para vermelho, simulando o aumento de força dos motores.
5. Ao remover o estímulo, tudo retorna gradualmente ao estado de cruzeiro.
