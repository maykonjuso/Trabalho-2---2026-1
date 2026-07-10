#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoOTA.h>

// Sensores
const uint8_t IR_PIN = 4;     // obstáculo, ativo em nível baixo
const uint8_t TILT_PIN = 33;  // inclinação/vibração, ativo em nível baixo

// LED 1: indicador de obstáculo (branco)
const uint8_t LED1_R = 13, LED1_G = 14, LED1_B = 16;
// LED 2: indicador de inclinação (magenta)
const uint8_t LED2_R = 17, LED2_G = 18, LED2_B = 19;
// LED 3: motor direito (gradiente verde -> amarelo -> vermelho por velocidade)
const uint8_t LED3_R = 21, LED3_G = 22, LED3_B = 23;
// LED 4: motor esquerdo
const uint8_t LED4_R = 25, LED4_G = 26, LED4_B = 27;

const char *AP_SSID = "ESP32-Robo";
const char *AP_PASSWORD = "robo12345";

const int PWM_FREQ = 5000;
const int PWM_RES_BITS = 8;
const float BRIGHTNESS_CAP = 1.0f; // TESTE: brilho máximo temporário para diagnóstico

const float BASE_SPEED = 0.35f;  // cruzeiro normal
const float TURN_FAST = 0.95f;   // roda externa da curva ao evitar obstáculo
const float TURN_SLOW = 0.08f;   // roda interna da curva
const float CLIMB_SPEED = 0.95f; // os dois motores force total ao subir
const float EASE = 0.04f;        // taxa de suavização por ciclo (menor = mais suave)

enum {
  CH_L1_R, CH_L1_G, CH_L1_B,
  CH_L2_R, CH_L2_G, CH_L2_B,
  CH_L3_R, CH_L3_G, CH_L3_B,
  CH_L4_R, CH_L4_G, CH_L4_B,
};

void attachRgb(uint8_t pinR, uint8_t pinG, uint8_t pinB, int chR, int chG, int chB) {
  ledcSetup(chR, PWM_FREQ, PWM_RES_BITS);
  ledcSetup(chG, PWM_FREQ, PWM_RES_BITS);
  ledcSetup(chB, PWM_FREQ, PWM_RES_BITS);
  ledcAttachPin(pinR, chR);
  ledcAttachPin(pinG, chG);
  ledcAttachPin(pinB, chB);
}

void writeRgb(int chR, int chG, int chB, float r, float g, float b) {
  ledcWrite(chR, (int)(r * BRIGHTNESS_CAP * 255));
  ledcWrite(chG, (int)(g * BRIGHTNESS_CAP * 255));
  ledcWrite(chB, (int)(b * BRIGHTNESS_CAP * 255));
}

// velocidade 0..1 -> verde (parado/devagar) a vermelho (acelerado)
void speedToColor(float speed, float &r, float &g, float &b) {
  speed = constrain(speed, 0.0f, 1.0f);
  r = constrain(speed * 2.0f, 0.0f, 1.0f);
  g = constrain((1.0f - speed) * 2.0f, 0.0f, 1.0f);
  b = 0.0f;
}

float smoothTo(float current, float target, float rate) {
  return current + (target - current) * rate;
}

float obstacleLevel = 0.0f;
float tiltLevel = 0.0f;
float rightSpeed = BASE_SPEED;
float leftSpeed = BASE_SPEED;

void setupOTA() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  Serial.print("Access Point criado. IP: ");
  Serial.println(WiFi.softAPIP());

  ArduinoOTA.setHostname("esp32-robo");
  ArduinoOTA.onStart([]() { Serial.println("OTA: iniciando atualizacao..."); });
  ArduinoOTA.onEnd([]() { Serial.println("OTA: concluido."); });
  ArduinoOTA.onError([](ota_error_t error) { Serial.printf("OTA erro [%u]\n", error); });
  ArduinoOTA.begin();
}

void setup() {
  Serial.begin(115200);

  attachRgb(LED1_R, LED1_G, LED1_B, CH_L1_R, CH_L1_G, CH_L1_B);
  attachRgb(LED2_R, LED2_G, LED2_B, CH_L2_R, CH_L2_G, CH_L2_B);
  attachRgb(LED3_R, LED3_G, LED3_B, CH_L3_R, CH_L3_G, CH_L3_B);
  attachRgb(LED4_R, LED4_G, LED4_B, CH_L4_R, CH_L4_G, CH_L4_B);

  pinMode(IR_PIN, INPUT);
  pinMode(TILT_PIN, INPUT);

  setupOTA();
  Serial.println("Robo simulado pronto.");
}

bool lastObstacle = false;
bool lastTilt = false;

void loop() {
  ArduinoOTA.handle();

  bool obstacle = (digitalRead(IR_PIN) == LOW);
  bool tilt = (digitalRead(TILT_PIN) == LOW);

  if (obstacle != lastObstacle || tilt != lastTilt) {
    Serial.printf("obstaculo=%s  inclinacao=%s\n",
                  obstacle ? "SIM" : "NAO", tilt ? "SIM" : "NAO");
    lastObstacle = obstacle;
    lastTilt = tilt;
  }

  float rightTarget, leftTarget;
  if (obstacle) {
    // meia volta: acelera a roda externa, freia a interna
    rightTarget = TURN_FAST;
    leftTarget = TURN_SLOW;
  } else if (tilt) {
    // subida: os dois motores ganham forca junto
    rightTarget = CLIMB_SPEED;
    leftTarget = CLIMB_SPEED;
  } else {
    rightTarget = BASE_SPEED;
    leftTarget = BASE_SPEED;
  }

  obstacleLevel = smoothTo(obstacleLevel, obstacle ? 1.0f : 0.0f, EASE);
  tiltLevel = smoothTo(tiltLevel, tilt ? 1.0f : 0.0f, EASE);
  rightSpeed = smoothTo(rightSpeed, rightTarget, EASE);
  leftSpeed = smoothTo(leftSpeed, leftTarget, EASE);

  writeRgb(CH_L1_R, CH_L1_G, CH_L1_B, obstacleLevel, obstacleLevel, obstacleLevel);
  writeRgb(CH_L2_R, CH_L2_G, CH_L2_B, tiltLevel, 0.0f, tiltLevel);

  float r3, g3, b3, r4, g4, b4;
  speedToColor(rightSpeed, r3, g3, b3);
  speedToColor(leftSpeed, r4, g4, b4);
  writeRgb(CH_L3_R, CH_L3_G, CH_L3_B, r3, g3, b3);
  writeRgb(CH_L4_R, CH_L4_G, CH_L4_B, r4, g4, b4);

  delay(20);
}
