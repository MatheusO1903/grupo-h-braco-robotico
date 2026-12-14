# Braço Robótico 4 Eixos (5 Motores) — IoT & Supervisório MQTT + SQLite (Grupo H)

Sistema de controle remoto, simulação e registro de telemetria para um braço robótico articulado de **4 graus de liberdade (5 servomotores)** utilizando **ESP32**, placa driver PWM **PCA9685**, protocolo **MQTT**, interface supervisória em **Node-RED Dashboard** e banco de dados **SQLite**.

---

## 👥 Integrantes — Grupo H
* **Matheus Henrique dos Santos Oliveira - RA: 2757516 - Turma S21**

---

## ⚙️ Mapeamento de Hardware (PCA9685 — Endereço I2C `0x40`)

| Junta / Eixo | Canal PCA9685 | Pino Espelho Wokwi | Faixa Angular | Observação Técnica |
| :--- | :---: | :---: | :---: | :--- |
| **Base (Rotação)** | Canal 0 | GPIO 13 | `0°` a `180°` | Rotação horizontal da torre |
| **Ombro Direito** | Canal 1 | GPIO 12 | `0°` a `180°` | Movimento principal do braço (`ang`) |
| **Ombro Esquerdo** | Canal 2 | GPIO 14 | `180°` a `0°` | Movimento espelhado sincronizado (`180 - ang`) |
| **Pulso** | Canal 3 | GPIO 27 | `0°` a `180°` | Articulação da extremidade |
| **Pinça (Garra)** | Canal 4 | GPIO 26 | `0°` a `90°` | Limitada mecanicamente a `90°` para evitar sobrecarga |

### Funcionalidades do Firmware (`src/main.cpp`)
* **Perfil de Rampa Suave (Ease-In-Out):** Aceleração e desaceleração progressivas a cada ciclo de 15 ms, eliminando trancos mecânicos.
* **Ajuste Dinâmico de Velocidade:** Controle de `10%` a `100%` em tempo real pelo Dashboard.
* **Auto-Relaxamento (Proteção contra Esbarrões):** Desliga o sinal PWM (`setPWM(canal, 0, 0)`) 1,5 s após concluir o movimento para evitar aquecimento ou esforço excessivo dos servos ao tocar no robô, com opção de travar o torque pelo painel.
* **Posição Inicial Persistente (`Home`):** Salva a postura inicial na memória Flash não-volátil (`Preferences`) do ESP32 e no SQLite.

---

## 📡 Arquitetura de Comunicação MQTT (`broker.hivemq.com:1883`)

* **`grupo_h/braco6dof/cmd/eixo`** *(Assinado pelo ESP32)*: Recebe comandos individuais de ângulo (`{"eixo": "base", "angulo": 90}`).
* **`grupo_h/braco6dof/cmd/vel`** *(Assinado pelo ESP32)*: Ajusta a velocidade de cruzeiro da rampa (`{"velocidade": 60}`).
* **`grupo_h/braco6dof/cmd/torque`** *(Assinado pelo ESP32)*: Alterna entre relaxar motores (`{"acao": "relaxar"}`) e manter torque (`{"acao": "manter"}`).
* **`grupo_h/braco6dof/cmd/home`** *(Assinado pelo ESP32)*: Grava nova posição inicial (`{"acao": "gravar"}`) ou retorna para ela (`{"acao": "ir"}`).
* **`grupo_h/braco6dof/telemetria`** *(Publicado pelo ESP32)*: Envia o estado consolidado de todos os canais ao finalizar cada movimento para registro no SQLite.

---

## 🖥️ Supervisório Node-RED & Banco SQLite (`nodered/flows.json`)

O painel (`http://localhost:1880/ui`) está dividido em dois módulos principais:
1. **Controle do Robô:** Sliders individuais para os 4 eixos, controle de velocidade da rampa e botões de relaxamento/travamento de torque.
2. **Rotinas e Histórico:** Botões para gravar/retornar à posição inicial (*Home*), gravar pontos-chave da rotina (`PASSO_ROTINA`) e visualizar os últimos 15 registros armazenados na tabela `telemetria_logs` do SQLite.

---

## 📂 Estrutura do Repositório

* `src/main.cpp` — Firmware completo em C++ (Arduino/PlatformIO) para ESP32 e PCA9685.
* `platformio.ini` — Configuração de compilação e bibliotecas (`Adafruit PWM Servo Driver`, `PubSubClient`, `ArduinoJson`, `ESP32Servo`).
* `diagram.json` & `wokwi.toml` — Esquema elétrico e configuração da simulação no Wokwi.
* `nodered/flows.json` — Fluxo exportado do Node-RED (MQTT, Dashboard e SQLite).
* `docs/` — Capturas de tela da simulação, fluxo Node-RED, painel supervisório e fotos/vídeos da bancada física.