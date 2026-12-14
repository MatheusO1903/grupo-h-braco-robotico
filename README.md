# 🤖 Grupo H — Braço Robótico com ESP32, PCA9685, MQTT, Node-RED e SQLite

Repositório oficial do **Grupo H** contendo o firmware, simulação eletrônica no Wokwi, fluxos do Node-RED, Dashboard web e persistência em banco de dados SQLite para controle supervisório IoT de um braço robótico de 6 servomotores.

## 👥 Integrantes — Grupo H
* **Matheus Henrique dos Santos Oliveira**
* *(Adicionar nome dos demais integrantes do Grupo H)*

---

## ⚙️ Mapeamento de Hardware (Driver PCA9685)
O protótipo utiliza **6 servomotores 9g** conectados à placa driver PWM **PCA9685** via barramento I2C (`SDA = GPIO 21`, `SCL = GPIO 22`), com atuação dupla espelhada no ombro para multiplicação de torque:

| Canal PCA9685 | Junta / Função | Comportamento no Firmware |
| :---: | :--- | :--- |
| **Canal 0** | **Base** | Rotação horizontal completa (`0°` a `180°`) |
| **Canal 1** | **Ombro (Lado Direito)** | Elevação principal (`angulo`) |
| **Canal 2** | **Ombro (Lado Esquerdo)** | Elevação espelhada sincronizada (`180° - angulo`) |
| **Canal 4** | **Cotovelo** | Articulação intermediária (`0°` a `180°`) |
| **Canal 5** | **Pulso** | Inclinação da extremidade (`0°` a `180°`) |
| **Canal 6** | **Pinça (Garra)** | Abertura e fechamento (`0°` a `180°`) |

---

## 🏗️ Requisitos Implementados pelo Grupo H
1. **MQTT via Node-RED:** Comunicação bidirecional em JSON utilizando o broker `broker.hivemq.com` nos tópicos exclusivos `grupo_h/braco6dof/...`.
2. **SQL via Node-RED (SQLite):** Banco `braco_robotico_grupo_h.db` com tabelas `logs_movimento` (telemetria automática) e `passos_rotina` (posições gravadas).
3. **Simulação via Wokwi:** Esquema completo em `diagram.json` e `wokwi.toml` simulando os 6 servomotores.
4. **Dashboard via Node-RED:** Painel interativo para movimentação suave dos eixos, gravação de passos e consulta ao histórico SQLite.

---

## 📡 Tópicos MQTT (Grupo H)
| Tópico | Direção | Exemplo de Payload JSON |
| :--- | :--- | :--- |
| `grupo_h/braco6dof/cmd/eixo` | Node-RED → ESP32 | `{"eixo": 1, "ang": 110}` |
| `grupo_h/braco6dof/cmd/rotina` | Node-RED → ESP32 | `{"angles": [90, 110, 75, 90, 45]}` |
| `grupo_h/braco6dof/telemetria` | ESP32 → Node-RED | `{"grupo":"Grupo H","evento":"POSICAO_ATINGIDA","base":90,"ombro_dir":110,"ombro_esq":70,"cotovelo":75,"pulso":90,"pinca":45}` |

---

## 📸 Evidências do Projeto
### Simulação no Wokwi
![Simulação Wokwi - Grupo H](docs/wokwi_simulacao.png)

### Fluxo Node-RED (MQTT + SQLite)
![Fluxo Node-RED - Grupo H](docs/nodered_fluxo.png)

### Dashboard e Consulta SQLite
![Dashboard Node-RED - Grupo H](docs/nodered_dashboard.png)

---

## 🚀 Como Executar
1. **Firmware:** Execute `python -m platformio run` no terminal do projeto.
2. **Wokwi:** Abra `diagram.json` com a extensão **Wokwi Simulator** e clique em **Start Simulation**.
3. **Node-RED:** Execute `node-red`, importe `nodered/flows.json`, clique em **Deploy** e abra `http://localhost:1880/ui`.