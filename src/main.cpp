#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include <ESP32Servo.h>
#include <ArduinoJson.h>
#include <Preferences.h>

// =========================================================================
// CREDENCIAIS WI-FI (Use "Wokwi-GUEST" para simular ou sua rede 2.4GHz real)
// =========================================================================
const char* ssid = "motog";
const char* password = "eletrica";

// =========================================================================
// CONFIGURAÇÃO MQTT - GRUPO H
// =========================================================================
const char* mqtt_server = "broker.hivemq.com";
const int mqtt_port = 1883;
const char* topic_cmd_eixo    = "grupo_h/braco6dof/cmd/eixo";
const char* topic_cmd_vel     = "grupo_h/braco6dof/cmd/vel";
const char* topic_cmd_torque  = "grupo_h/braco6dof/cmd/torque";
const char* topic_cmd_home    = "grupo_h/braco6dof/cmd/home";
const char* topic_telemetria  = "grupo_h/braco6dof/telemetria";

// =========================================================================
// MAPEAMENTO DE CANAIS NA PCA9685 (4 EIXOS / 5 MOTORES)
// =========================================================================
#define SERVOMIN  130
#define SERVOMAX  480
#define SERVO_FREQ 50

const uint8_t CANAL_BASE       = 0; // Rotação (0 - 180)
const uint8_t CANAL_OMBRO_DIR  = 1; // Ombro Direito (0 - 180)
const uint8_t CANAL_OMBRO_ESQ  = 2; // Ombro Esquerdo Espelhado (180 - ang)
const uint8_t CANAL_PULSO      = 3; // Pulso (0 - 180)
const uint8_t CANAL_PINCA      = 4; // Pinça (0 - 90)

// Pinos virtuais para espelhamento no Wokwi
const int PIN_WOKWI_BASE      = 13;
const int PIN_WOKWI_OMBRO_DIR = 12;
const int PIN_WOKWI_OMBRO_ESQ = 14;
const int PIN_WOKWI_PULSO     = 27;
const int PIN_WOKWI_PINCA     = 26;

WiFiClient espClient;
PubSubClient client(espClient);
Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver(0x40);
Preferences preferences;

Servo simBase, simOmbroDir, simOmbroEsq, simPulso, simPinca;

// Estados de posição (4 eixos: 0=Base, 1=Ombro, 2=Pulso, 3=Pinça)
float posAtual[4]   = {90.0, 90.0, 90.0, 45.0};
float posInicio[4]  = {90.0, 90.0, 90.0, 45.0};
float posAlvo[4]    = {90.0, 90.0, 90.0, 45.0};
float posHome[4]    = {90.0, 90.0, 90.0, 45.0};

int velocidadePct = 60;           // 10% a 100%
bool autoRelaxar = true;          // Desliga PWM após parar para não forçar
bool motoresEnergizados = true;
unsigned long ultimoMovimentoMs = 0;
unsigned long ultimaAtualizacaoRampaMs = 0;

int anguloParaPulso(int angulo) {
  angulo = constrain(angulo, 0, 180);
  return map(angulo, 0, 180, SERVOMIN, SERVOMAX);
}

void desligarPulsoMotores() {
  if (!motoresEnergizados) return;
  pwm.setPWM(CANAL_BASE, 0, 0);
  pwm.setPWM(CANAL_OMBRO_DIR, 0, 0);
  pwm.setPWM(CANAL_OMBRO_ESQ, 0, 0);
  pwm.setPWM(CANAL_PULSO, 0, 0);
  pwm.setPWM(CANAL_PINCA, 0, 0);
  motoresEnergizados = false;
  Serial.println("[Grupo H] Motores relaxados (PWM desligado para protecao).");
}

void aplicarPosicoesHardware() {
  int angBase  = constrain((int)round(posAtual[0]), 0, 180);
  int angOmbro = constrain((int)round(posAtual[1]), 0, 180);
  int angOmbroInv = 180 - angOmbro;
  int angPulso = constrain((int)round(posAtual[2]), 0, 180);
  int angPinca = constrain((int)round(posAtual[3]), 0, 90);

  // PCA9685 Físico
  pwm.setPWM(CANAL_BASE, 0, anguloParaPulso(angBase));
  pwm.setPWM(CANAL_OMBRO_DIR, 0, anguloParaPulso(angOmbro));
  pwm.setPWM(CANAL_OMBRO_ESQ, 0, anguloParaPulso(angOmbroInv));
  pwm.setPWM(CANAL_PULSO, 0, anguloParaPulso(angPulso));
  pwm.setPWM(CANAL_PINCA, 0, anguloParaPulso(angPinca));

  // Wokwi Simulação
  simBase.write(angBase);
  simOmbroDir.write(angOmbro);
  simOmbroEsq.write(angOmbroInv);
  simPulso.write(angPulso);
  simPinca.write(angPinca);

  motoresEnergizados = true;
}

void publicarTelemetria(const char* origem) {
  if (!client.connected()) return;
  JsonDocument doc;
  doc["grupo"]      = "Grupo H";
  doc["origem"]     = origem;
  doc["base"]       = (int)round(posAtual[0]);
  doc["ombro_dir"]  = (int)round(posAtual[1]);
  doc["ombro_esq"]  = 180 - (int)round(posAtual[1]);
  doc["pulso"]      = (int)round(posAtual[2]);
  doc["pinca"]      = (int)round(posAtual[3]);
  doc["velocidade"] = velocidadePct;

  char buffer[256];
  serializeJson(doc, buffer);
  client.publish(topic_telemetria, buffer);
}

void definirNovoAlvo(int eixoIdx, int novoAngulo) {
  if (eixoIdx < 0 || eixoIdx > 3) return;
  if (eixoIdx == 3) {
    novoAngulo = constrain(novoAngulo, 0, 90); // Limite físico da pinça em 90°
  } else {
    novoAngulo = constrain(novoAngulo, 0, 180);
  }
  posInicio[eixoIdx] = posAtual[eixoIdx];
  posAlvo[eixoIdx]   = (float)novoAngulo;
  ultimoMovimentoMs  = millis();
}

void callbackMQTT(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  String topicoStr = String(topic);

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, msg);

  if (topicoStr == topic_cmd_eixo && !err) {
    String eixo = doc["eixo"] | "";
    int angulo  = doc["angulo"] | 90;

    if (eixo == "base")       definirNovoAlvo(0, angulo);
    else if (eixo == "ombro") definirNovoAlvo(1, angulo);
    else if (eixo == "pulso") definirNovoAlvo(2, angulo);
    else if (eixo == "pinca") definirNovoAlvo(3, angulo);
  }
  else if (topicoStr == topic_cmd_vel) {
    int v = err ? msg.toInt() : (doc["velocidade"] | 60);
    velocidadePct = constrain(v, 10, 100);
    Serial.printf("[Grupo H] Velocidade ajustada para: %d%%\n", velocidadePct);
  }
  else if (topicoStr == topic_cmd_torque) {
    String acao = err ? msg : (doc["acao"] | "");
    if (acao == "relaxar") {
      autoRelaxar = true;
      desligarPulsoMotores();
    } else if (acao == "manter") {
      autoRelaxar = false;
      aplicarPosicoesHardware();
      Serial.println("[Grupo H] Modo torque continuo ativado.");
    }
  }
  else if (topicoStr == topic_cmd_home) {
    String acao = err ? msg : (doc["acao"] | "");
    if (acao == "gravar") {
      for (int i = 0; i < 4; i++) posHome[i] = posAtual[i];
      preferences.begin("grupo_h", false);
      preferences.putFloat("h0", posHome[0]);
      preferences.putFloat("h1", posHome[1]);
      preferences.putFloat("h2", posHome[2]);
      preferences.putFloat("h3", posHome[3]);
      preferences.end();
      Serial.println("[Grupo H] Nova Posicao Inicial (Home) salva na Flash!");
      publicarTelemetria("HOME_GRAVADO");
    } else if (acao == "ir") {
      for (int i = 0; i < 4; i++) definirNovoAlvo(i, (int)round(posHome[i]));
      Serial.println("[Grupo H] Retornando suavemente para Posicao Inicial...");
    }
  }
}

void conectarWiFi() {
  Serial.print("[Grupo H] Conectando Wi-Fi");
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n[Grupo H] Wi-Fi Conectado!");
}

void reconectarMQTT() {
  while (!client.connected()) {
    String clientId = "ESP32_GrupoH_" + String(random(0xffff), HEX);
    if (client.connect(clientId.c_str())) {
      Serial.println("[Grupo H] MQTT Conectado!");
      client.subscribe(topic_cmd_eixo);
      client.subscribe(topic_cmd_vel);
      client.subscribe(topic_cmd_torque);
      client.subscribe(topic_cmd_home);
      publicarTelemetria("BOOT_INICIAL");
    } else {
      delay(2000);
    }
  }
}

void atualizarRampaSuave() {
  unsigned long agora = millis();
  if (agora - ultimaAtualizacaoRampaMs < 15) return; // Atualiza a cada 15ms (~66 Hz)
  ultimaAtualizacaoRampaMs = agora;

  bool algumMoveu = false;
  // Passo máximo por ciclo proporcional à velocidade escolhida (0.3° a 4.5° por 15ms)
  float passoMax = map(velocidadePct, 10, 100, 3, 45) / 10.0;

  for (int i = 0; i < 4; i++) {
    float erro = posAlvo[i] - posAtual[i];
    if (abs(erro) > 0.2) {
      algumMoveu = true;
      float distTotal = abs(posAlvo[i] - posInicio[i]);
      float prog = (distTotal > 1.0) ? (abs(posAtual[i] - posInicio[i]) / distTotal) : 1.0;
      prog = constrain(prog, 0.0, 1.0);

      // Perfil trapezoidal com rampa suave de aceleração e desaceleração (mínimo 25% nas pontas)
      float fatorRampa = sin(prog * PI);
      float multiplicador = 0.25 + 0.75 * fatorRampa;
      float incremento = passoMax * multiplicador;

      if (abs(erro) <= incremento) {
        posAtual[i] = posAlvo[i];
      } else {
        posAtual[i] += (erro > 0 ? incremento : -incremento);
      }
    }
  }

  if (algumMoveu) {
    aplicarPosicoesHardware();
    ultimoMovimentoMs = agora;
  } else {
    // Publica telemetria final assim que conclui o movimento
    static bool jaPublicouParada = true;
    if (agora - ultimoMovimentoMs < 100) {
      jaPublicouParada = false;
    } else if (!jaPublicouParada) {
      publicarTelemetria("SLIDER_MOV");
      jaPublicouParada = true;
    }

    // Desliga o PWM 1.5s após parar para evitar que o servo force se alguém esbarrar
    if (autoRelaxar && motoresEnergizados && (agora - ultimoMovimentoMs > 1500)) {
      desligarPulsoMotores();
    }
  }
}

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);

  // Carrega posição inicial (Home) salva na memória Flash do ESP32
  preferences.begin("grupo_h", true);
  posHome[0] = preferences.getFloat("h0", 90.0);
  posHome[1] = preferences.getFloat("h1", 90.0);
  posHome[2] = preferences.getFloat("h2", 90.0);
  posHome[3] = preferences.getFloat("h3", 45.0);
  preferences.end();

  for (int i = 0; i < 4; i++) {
    posAtual[i]  = posHome[i];
    posInicio[i] = posHome[i];
    posAlvo[i]   = posHome[i];
  }

  pwm.begin();
  pwm.setOscillatorFrequency(27000000);
  pwm.setPWMFreq(SERVO_FREQ);
  delay(10);

  simBase.attach(PIN_WOKWI_BASE);
  simOmbroDir.attach(PIN_WOKWI_OMBRO_DIR);
  simOmbroEsq.attach(PIN_WOKWI_OMBRO_ESQ);
  simPulso.attach(PIN_WOKWI_PULSO);
  simPinca.attach(PIN_WOKWI_PINCA);

  aplicarPosicoesHardware();
  ultimoMovimentoMs = millis();

  conectarWiFi();
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callbackMQTT);
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) conectarWiFi();
  if (!client.connected()) reconectarMQTT();
  client.loop();
  atualizarRampaSuave();
}