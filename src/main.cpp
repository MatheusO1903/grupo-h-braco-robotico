#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <ESP32Servo.h>
#include <Adafruit_PWMServoDriver.h>

const char* ssid = "Wokwi-GUEST";
const char* password = "";

const char* mqtt_server = "broker.hivemq.com";
const int mqtt_port = 1883;

const char* TOPIC_CMD_EIXO   = "grupo_h/braco6dof/cmd/eixo";
const char* TOPIC_CMD_ROTINA = "grupo_h/braco6dof/cmd/rotina";
const char* TOPIC_TELEMETRIA = "grupo_h/braco6dof/telemetria";

Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver(0x40);
#define SERVOMIN  115
#define SERVOMAX  505

Servo simBase, simOmbroDir, simOmbroEsq, simCotovelo, simPulso, simPinca;

#define NUM_EIXOS 5

const uint8_t CANAL_BASE      = 0;
const uint8_t CANAL_OMBRO_DIR = 1;
const uint8_t CANAL_OMBRO_ESQ = 2;
const uint8_t CANAL_COTOVELO  = 4;
const uint8_t CANAL_PULSO     = 5;
const uint8_t CANAL_PINCA     = 6;

WiFiClient espClient;
PubSubClient client(espClient);

float anguloAtual[NUM_EIXOS] = {90, 90, 90, 90, 90};
int anguloAlvo[NUM_EIXOS]    = {90, 90, 90, 90, 90};
int velocidade = 15;
unsigned long ultimoTempo = 0;
bool precisaPublicar = false;

uint16_t grausParaPulso(int graus) {
  return map(constrain(graus, 0, 180), 0, 180, SERVOMIN, SERVOMAX);
}

void moverEixoFisico(int eixo, int graus) {
  graus = constrain(graus, 0, 180);
  switch (eixo) {
    case 0:
      pwm.setPWM(CANAL_BASE, 0, grausParaPulso(graus));
      simBase.write(graus);
      break;
    case 1:
      pwm.setPWM(CANAL_OMBRO_DIR, 0, grausParaPulso(graus));
      pwm.setPWM(CANAL_OMBRO_ESQ, 0, grausParaPulso(180 - graus));
      simOmbroDir.write(graus);
      simOmbroEsq.write(180 - graus);
      break;
    case 2:
      pwm.setPWM(CANAL_COTOVELO, 0, grausParaPulso(graus));
      simCotovelo.write(graus);
      break;
    case 3:
      pwm.setPWM(CANAL_PULSO, 0, grausParaPulso(graus));
      simPulso.write(graus);
      break;
    case 4:
      pwm.setPWM(CANAL_PINCA, 0, grausParaPulso(graus));
      simPinca.write(graus);
      break;
  }
}

void publicarTelemetria(const char* evento) {
  JsonDocument doc;
  doc["grupo"]      = "Grupo H";
  doc["evento"]     = evento;
  doc["base"]       = (int)anguloAtual[0];
  doc["ombro_dir"]  = (int)anguloAtual[1];
  doc["ombro_esq"]  = 180 - (int)anguloAtual[1];
  doc["cotovelo"]   = (int)anguloAtual[2];
  doc["pulso"]      = (int)anguloAtual[3];
  doc["pinca"]      = (int)anguloAtual[4];

  char buffer[256];
  serializeJson(doc, buffer);
  client.publish(TOPIC_TELEMETRIA, buffer);
}

void callbackMQTT(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  String topico = String(topic);

  if (topico == TOPIC_CMD_EIXO) {
    JsonDocument doc;
    if (!deserializeJson(doc, msg)) {
      int eixo = doc["eixo"];
      int ang  = doc["ang"];
      if (eixo >= 0 && eixo < NUM_EIXOS) {
        anguloAlvo[eixo] = constrain(ang, 0, 180);
        precisaPublicar = true;
      }
    }
  } 
  else if (topico == TOPIC_CMD_ROTINA) {
    JsonDocument doc;
    if (!deserializeJson(doc, msg)) {
      JsonArray arr = doc["angles"];
      for (int i = 0; i < NUM_EIXOS && i < arr.size(); i++) {
        anguloAlvo[i] = constrain((int)arr[i], 0, 180);
      }
      precisaPublicar = true;
    }
  }
}

void reconnectMQTT() {
  while (!client.connected()) {
    String clientId = "ESP32-GrupoH-" + String(random(0xffff), HEX);
    if (client.connect(clientId.c_str())) {
      client.subscribe(TOPIC_CMD_EIXO);
      client.subscribe(TOPIC_CMD_ROTINA);
      publicarTelemetria("CONECTADO");
      Serial.println("[Grupo H] MQTT Conectado!");
    } else {
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);

  simBase.attach(13);
  simOmbroDir.attach(12);
  simOmbroEsq.attach(14);
  simCotovelo.attach(27);
  simPulso.attach(26);
  simPinca.attach(25);

  pwm.begin();
  pwm.setOscillatorFrequency(27000000);
  pwm.setPWMFreq(50);

  for (int i = 0; i < NUM_EIXOS; i++) {
    moverEixoFisico(i, 90);
  }

  WiFi.begin(ssid, password);
  Serial.print("[Grupo H] Conectando Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.println("\n[Grupo H] Wi-Fi Conectado!");

  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callbackMQTT);
}

void loop() {
  if (!client.connected()) reconnectMQTT();
  client.loop();

  if (millis() - ultimoTempo >= (unsigned long)velocidade) {
    ultimoTempo = millis();
    bool emMovimento = false;

    for (int i = 0; i < NUM_EIXOS; i++) {
      if (abs(anguloAtual[i] - anguloAlvo[i]) > 0.5) {
        emMovimento = true;
        if (anguloAtual[i] < anguloAlvo[i]) anguloAtual[i] += 1.0;
        else anguloAtual[i] -= 1.0;
        moverEixoFisico(i, (int)anguloAtual[i]);
      }
    }

    if (!emMovimento && precisaPublicar) {
      precisaPublicar = false;
      publicarTelemetria("POSICAO_ATINGIDA");
    }
  }
}