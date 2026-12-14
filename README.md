# Braço Robótico 4 Eixos (5 Motores) — IoT & Supervisório MQTT + SQLite (Grupo H)

Sistema de controle remoto, simulação e automação de rotinas para um braço robótico articulado de **4 graus de liberdade (5 servomotores)** utilizando **ESP32**, driver PWM **PCA9685**, protocolo **MQTT**, interface supervisória **Node-RED Dashboard** e banco de dados **SQLite**.

---

## 👥 Integrantes — Grupo H
* **Matheus Henrique dos Santos Oliveira - RA: 2757516 - Turma: S21**

---

## 📸 Visão Geral do Projeto (Simulação, Fluxo e Bancada Física)

### 1. Montagem Física na Bancada (ESP32 + PCA9685 + 5 Servos)
![Montagem Física do Braço Robótico](docs/bancada_hardware.jpg)

### 2. Simulação de Hardware no Wokwi
![Simulação no Wokwi](docs/wokwi_simulacao.png)

### 3. Fluxo de Automação e Banco de Dados no Node-RED
![Fluxo Node-RED](docs/nodered_fluxo.png)

### 4. Painel Supervisório (Dashboard Web)
![Dashboard Supervisório](docs/nodered_dashboard.png)

---

## ⚙️ Mapeamento de Hardware (PCA9685 — Endereço I2C `0x40`)

| Junta / Eixo | Canal PCA9685 | Pino Espelho Wokwi | Faixa Angular | Observação Técnica |
| :--- | :---: | :---: | :---: | :--- |
| **Base (Rotação)** | Canal 0 | GPIO 13 | `0°` a `180°` | Rotação horizontal da torre |
| **Ombro Direito** | Canal 1 | GPIO 12 | `0°` a `180°` | Movimento principal do braço (`ang`) |
| **Ombro Esquerdo** | Canal 2 | GPIO 14 | `180°` a `0°` | Movimento espelhado sincronizado (`180 - ang`) |
| **Pulso** | Canal 3 | GPIO 27 | `0°` a `180°` | Articulação da extremidade |
| **Pinça (Garra)** | Canal 4 | GPIO 26 | `0°` a `90°` | Limitada mecanicamente a `90°` para evitar sobrecarga |

---

## 🚀 Passo a Passo de Execução do Sistema

1. **Gravar o Firmware no ESP32:**
   * Configure o nome e a senha da sua rede Wi-Fi **2,4 GHz** em `src/main.cpp`.
   * Compile e envie o código para a placa via PlatformIO (`pio run --target upload` ou `python -m platformio run --target upload`).
2. **Alimentar o Hardware:**
   * Conecte o barramento I2C (`SDA` no GPIO 21, `SCL` no GPIO 22, `VCC` no `3V3` e `GND` comum) na placa **PCA9685**.
   * Ligue a fonte externa dedicada de **5V** nos bornes `V+` e `GND` da PCA9685 para alimentar os 5 servomotores.
3. **Iniciar o Supervisório Node-RED:**
   * No terminal do computador, execute o comando `node-red`.
   * Acesse o editor em `http://localhost:1880`, importe o arquivo `nodered/flows.json` e clique em **Deploy**.
4. **Controlar o Robô pelo Navegador:**
   * Abra o painel operacional em `http://localhost:1880/ui`.

---

## 🎛️ Guia de Funcionamento dos Controles do Dashboard

### Módulo 1: Controle do Robô

* **Sliders das Juntas (`Base`, `Ombro`, `Pulso`, `Pinça`):**
  * Enviam o ângulo desejado via MQTT (`grupo_h/braco6dof/cmd/eixo`). O ESP32 aplica uma **rampa suave de aceleração e desaceleração**, evitando trancos mecânicos. O slider da **Pinça** é restrito até `90°` para não forçar as engrenagens.
* **Slider `Velocidade & Rampa (10% a 100%)`:**
  * Ajusta em tempo real a velocidade de deslocamento dos servomotores (`grupo_h/braco6dof/cmd/vel`), permitindo movimentos lentos de precisão ou deslocamentos rápidos.
* **Botão `🔓 Relaxar Motores (Sem Força)`:**
  * Desliga imediatamente o sinal PWM enviado aos servos (`setPWM(canal, 0, 0)`). Isso deixa as articulações leves para ajuste manual e impede que o motor force ou aqueça caso alguém esbarre no braço (o ESP32 também ativa esse modo automaticamente 1,5 s após concluir cada movimento).
* **Botão `🔒 Travar Posição (Torque Ativo)`:**
  * Mantém o sinal PWM continuamente energizado mesmo com o robô parado, garantindo firmeza máxima quando o braço estiver segurando uma carga suspensa.

### Módulo 2: Rotinas e Histórico (SQLite)

* **Botão `🏠 GRAVAR POSIÇÃO INICIAL`:**
  * Salva a postura atual de todas as juntas como o ponto de repouso (*Home*) na memória Flash não-volátil (`Preferences`) do ESP32 e registra o evento (`HOME_GRAVADO`) no SQLite. Sempre que o robô for ligado ou reiniciado, ele assumirá essa posição.
* **Botão `↩️ IR PARA POSIÇÃO INICIAL`:**
  * Faz todos os motores retornarem simultânea e suavemente para a posição inicial gravada.
* **Botão `💾 GRAVAR PASSO DA ROTINA`:**
  * Captura uma "fotografia" dos ângulos atuais do braço robótico e armazena no banco SQLite com a etiqueta azul `PASSO_ROTINA`, permitindo montar uma sequência ordenada de pontos-chave (*waypoints*).
* **Botão `▶️ EXECUTAR ROTINA`:**
  * Lê no banco SQLite todos os passos gravados (`PASSO_ROTINA`) na ordem em que foram criados e envia cada posição sequencialmente para o robô com intervalos de **2 segundos** entre cada passo.
* **Botão `🗑️ LIMPAR ROTINA`:**
  * Apaga do banco de dados apenas os passos marcados como `PASSO_ROTINA` para que você possa gravar uma nova sequência do zero, preservando o histórico de movimentos e a posição inicial.
* **Botão `🔄 ATUALIZAR HISTÓRICO` & Tabela SQLite:**
  * Consulta e exibe os últimos 15 registros salvos no banco `telemetria_logs` (mostrando ID, horário, tipo de evento e ângulos exatos de cada canal).

---

## 📂 Estrutura do Repositório

* `src/main.cpp` — Firmware C++ (Arduino/PlatformIO) para ESP32 e PCA9685.
* `platformio.ini` — Dependências e configurações de compilação.
* `diagram.json` & `wokwi.toml` — Esquema elétrico e configuração da simulação no Wokwi.
* `nodered/flows.json` — Fluxo completo do Node-RED (MQTT, Dashboard e SQLite).
* `docs/` — Fotos da bancada física e capturas de tela do projeto.
