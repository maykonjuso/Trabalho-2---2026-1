# Firmware — Protótipo ESP32

Protótipo funcional em ESP32 (PlatformIO, framework Arduino) que simula o comportamento reativo de sensoriamento e locomoção do Roomba 600, usando 4 LEDs RGB como indicadores visuais no lugar de motores e atuadores reais.

## Pinagem

| Componente | Sinal | Pino ESP32 |
|---|---|---|
| LED 1 (indicador de obstáculo) | R / G / B | D13 / D14 / D16 |
| LED 2 (indicador de inclinação) | R / G / B | D17 / D18 / D19 |
| LED 3 (motor direito, simulado) | R / G / B | D21 / D22 / D23 |
| LED 4 (motor esquerdo, simulado) | R / G / B | D25 / D26 / D27 |
| Sensor de obstáculo (IR-08H) | OUT | D4 |
| Sensor de inclinação (KY-020) | S | D33 |

Todos os LEDs são catodo comum (`-` no GND). Sensores: VCC em 3V3, GND em GND. O pino EN do IR-08H não deve ser conectado a nada.

## Lógica de comportamento

- **LED 1** acende (branco) enquanto o sensor de obstáculo estiver ativo.
- **LED 2** acende (magenta) enquanto o sensor de inclinação estiver ativo.
- **LED 3/4** representam a velocidade dos motores direito/esquerdo por cor: verde (devagar) → amarelo → vermelho (acelerado). Todas as transições (acender/apagar, mudança de cor) são suavizadas ao longo do tempo, sem saltos bruscos.
- **Obstáculo detectado:** simula meia-volta — motor direito acelera (vermelho), motor esquerdo desacelera (verde), fazendo o robô girar no próprio eixo.
- **Inclinação detectada:** simula subida de rampa — os dois motores aceleram juntos (vermelho) para ganhar força.
- Sem sensores ativos: os dois motores voltam à velocidade de cruzeiro.

## Conectividade

O firmware sobe um Access Point WiFi próprio (`ESP32-Robo`) com OTA (`ArduinoOTA`) habilitado, permitindo reprogramação sem cabo de dados USB (só energia) depois da primeira gravação.

## Compilar e gravar

```bash
# via USB (primeira gravação, ou sempre que preferir cabo)
pio run -e esp32dev --target upload

# via WiFi, depois de conectar o PC na rede ESP32-Robo (senha: robo12345)
pio run -e esp32dev_ota --target upload
```
