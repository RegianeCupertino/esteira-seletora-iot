# Monitoramento de Esteira Industrial com IoT e AWS

Projeto Integrador desenvolvido no curso de **Sistemas Embarcados** da **FATEC Santo André**.  
O sistema realiza o monitoramento e a telemetria de uma esteira industrial em tempo real, integrando dispositivos embarcados com serviços em nuvem da **AWS**, um painel web e um aplicativo mobile.

---

## 🎯 Objetivo

Coletar dados operacionais da esteira em tempo real, enviá-los de forma segura para a nuvem via protocolo **MQTT** e disponibilizar visualização clara para acompanhamento e análise de desempenho, além de controle de acesso de usuários.

---

## 🏗️ Arquitetura e Tecnologias Utilizadas

* **Embarcados & IoT:** ESP32 / Arduino (linguagem C/C++), sensores de monitoramento e comunicação via MQTT.
* **Nuvem (AWS):**
  * **AWS IoT Core:** Recebimento e roteamento seguro das mensagens MQTT vindas da esteira.
  * **Amazon DynamoDB & Amazon Timestream:** Armazenamento de dados e séries temporais de telemetria.
  * **Amazon Cognito:** Autenticação e controle de acesso dos usuários.
  * **AWS Amplify:** Hospedagem e integração do dashboard web.
  * **Amazon QuickSight:** Visualização de métricas e análise de dados.
* **Frontend & Mobile:**
  * Dashboard web em tempo real.
  * Aplicativo mobile desenvolvido e testado no **Android Studio**.

---

## 📂 Estrutura do Repositório

```text
├── firmware/        # Código-fonte do microcontrolador (C/C++)
├── web/             # Interface e dashboard web
├── mobile/          # Aplicativo Android (Android Studio)
└── docs/            # Diagramas, esquemas elétricos e documentação
