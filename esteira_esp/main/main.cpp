// ============================================================================
// BIBLIOTECAS PADRÃO E DO SISTEMA OPERACIONAL (FREERTOS)
// ============================================================================
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// ============================================================================
// BIBLIOTECAS DE REDE, HARDWARE E PROTOCOLOS DO ESP-IDF
// ============================================================================
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_err.h"
#include "nvs_flash.h"
#include "mqtt_client.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/i2c.h"
#include "cJSON.h"

static const char *TAG = "ESTEIRA_AWS";

// ============================================================================
// CONFIGURAÇÕES DE REDE WI-FI E AWS IOT CORE
// ============================================================================
#define WIFI_SSID           "AndroidAP4650"
#define WIFI_PASS           "24252627"
#define AWS_IOT_ENDPOINT    "mqtts://a1a2p8bifpag76-ats.iot.us-east-1.amazonaws.com:8883"
#define CLIENT_ID           "ESP32_S3_Esteira"

#define TOPIC_PUB_STATUS    "esteira/status"
#define TOPIC_SUB_COMANDO   "esteira/comando"

extern const uint8_t aws_root_ca_pem_start[] asm("_binary_AmazonRootCA1_pem_start");
extern const uint8_t certificate_pem_crt_start[] asm("_binary_certificate_pem_crt_start");
extern const uint8_t private_pem_key_start[] asm("_binary_private_pem_key_start");

// ============================================================================
// PINAGEM E PARÂMETROS DO MOTOR DA ESTEIRA (L298N - CANAL A)
// ============================================================================
#define IN1                 GPIO_NUM_17
#define IN2                 GPIO_NUM_18
#define ENA                 GPIO_NUM_16

#define FORCA_PULSO         230     // Potência do pulso para vencer o atrito da lona (0 a 255)
#define TEMPO_ANDA_MS       40      // Impulso mais curto para esteira andar bem devagar
#define TEMPO_PARA_MS       260     // Pausa maior entre os impulsos (era 140)
#define FREQUENCIA_MOTOR    20000   // 20 kHz (silencioso)

// ============================================================================
// PINAGEM E PARÂMETROS DOS SERVOS (TIMER 1 - 50Hz, 14 BITS)
// ============================================================================
#define PIN_SERVO_VERMELHO  GPIO_NUM_4
#define PIN_SERVO_VERDE     GPIO_NUM_5
#define ANGULO_REPOUSO      0
#define ANGULO_ABERTURA     90      // 90 graus anti-horário

// ============================================================================
// PINAGEM DO SENSOR DE COR TCS34725 (I2C)
// ============================================================================
#define I2C_MASTER_SDA_IO   GPIO_NUM_8
#define I2C_MASTER_SCL_IO   GPIO_NUM_9
#define I2C_MASTER_NUM      I2C_NUM_0
#define TCS34725_ADDR       0x29

// ============================================================================
// VARIÁVEIS GLOBAIS DE CONTROLE E ESTRUTURA DOS SERVOS
// ============================================================================
static esp_mqtt_client_handle_t mqtt_client = NULL;
static volatile bool esteira_ligada = true; // Inicia ligada automaticamente
static int cont_vermelho = 0;
static int cont_verde = 0;

typedef struct {
    ledc_channel_t canal;
    uint32_t atraso_inicial_ms;
} servo_params_t;

// ============================================================================
// FUNÇÕES DOS SERVO MOTORES
// ============================================================================
static uint32_t angulo_para_duty(int angulo) {
    float pulso_ms = 0.5f + ((float)angulo / 180.0f) * 2.0f;
    return (uint32_t)((pulso_ms / 20.0f) * 16383.0f);
}

static void mover_servo(ledc_channel_t canal, int angulo) {
    ledc_set_duty(LEDC_LOW_SPEED_MODE, canal, angulo_para_duty(angulo));
    ledc_update_duty(LEDC_LOW_SPEED_MODE, canal);
}

static void acionar_descarte_task(void *pvParameters) {
    servo_params_t *params = (servo_params_t *)pvParameters;
    ledc_channel_t canal = params->canal;
    uint32_t atraso = params->atraso_inicial_ms;
    free(params); // Libera a memória alocada para os parâmetros

    // Aguarda o tempo de deslocamento da peça na esteira (8s vermelho / 4s verde)
    if (atraso > 0) {
        ESP_LOGI(TAG, "Servo canal %d -> aguardando %lu ms para acionar...", canal, atraso);
        vTaskDelay(pdMS_TO_TICKS(atraso));
    }

    ESP_LOGI(TAG, "Servo canal %d -> girando 90 graus e parando por 5 segundos", canal);
    mover_servo(canal, ANGULO_ABERTURA);
    vTaskDelay(pdMS_TO_TICKS(5000)); // Permanece 5 segundos parado em 90 graus

    ESP_LOGI(TAG, "Servo canal %d -> retornando para 0 graus", canal);
    mover_servo(canal, ANGULO_REPOUSO);
    vTaskDelete(NULL);
}

// Função auxiliar para disparar o servo com o atraso desejado
static void agendar_servo(ledc_channel_t canal, uint32_t atraso_ms, const char *nome_task) {
    servo_params_t *params = (servo_params_t *)malloc(sizeof(servo_params_t));
    if (params != NULL) {
        params->canal = canal;
        params->atraso_inicial_ms = atraso_ms;
        xTaskCreate(acionar_descarte_task, nome_task, 2048, params, 5, NULL);
    }
}

// ============================================================================
// TAREFA DO MOTOR DA ESTEIRA (MOVIMENTO LENTO PULSADO DE ALTO TORQUE)
// ============================================================================
static void motor_esteira_task(void *pvParameters) {
    ESP_LOGI(TAG, "Task do motor iniciada (Forca: %d/255 | Anda: %dms | Para: %dms)",
             FORCA_PULSO, TEMPO_ANDA_MS, TEMPO_PARA_MS);

    while (true) {
        if (esteira_ligada) {
            gpio_set_level(IN1, 1);
            gpio_set_level(IN2, 0);

            ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, FORCA_PULSO);
            ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
            vTaskDelay(pdMS_TO_TICKS(TEMPO_ANDA_MS));

            if (!esteira_ligada) continue;

            ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
            ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
            vTaskDelay(pdMS_TO_TICKS(TEMPO_PARA_MS));
        } else {
            gpio_set_level(IN1, 0);
            gpio_set_level(IN2, 0);
            ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
            ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}

// ============================================================================
// INICIALIZAÇÃO DE HARDWARE (MOTOR, SERVOS E I2C)
// ============================================================================
static void init_hardware(void) {
    // 1. Pinos de sentido e PWM do Motor (Timer 0, Canal 0)
    gpio_reset_pin(IN1);
    gpio_reset_pin(IN2);
    gpio_set_direction(IN1, GPIO_MODE_OUTPUT);
    gpio_set_direction(IN2, GPIO_MODE_OUTPUT);
    gpio_set_level(IN1, 1);
    gpio_set_level(IN2, 0);

    ledc_timer_config_t timer_motor = {};
    timer_motor.speed_mode      = LEDC_LOW_SPEED_MODE;
    timer_motor.timer_num       = LEDC_TIMER_0;
    timer_motor.duty_resolution = LEDC_TIMER_8_BIT;
    timer_motor.freq_hz         = FREQUENCIA_MOTOR;
    timer_motor.clk_cfg         = LEDC_AUTO_CLK;
    ESP_ERROR_CHECK(ledc_timer_config(&timer_motor));

    ledc_channel_config_t canal_motor = {};
    canal_motor.gpio_num   = ENA;
    canal_motor.speed_mode = LEDC_LOW_SPEED_MODE;
    canal_motor.channel    = LEDC_CHANNEL_0;
    canal_motor.timer_sel  = LEDC_TIMER_0;
    canal_motor.duty       = 0;
    canal_motor.hpoint     = 0;
    ESP_ERROR_CHECK(ledc_channel_config(&canal_motor));

    // 2. PWM dos Servos (Timer 1, Canais 1 e 2)
    ledc_timer_config_t timer_servos = {};
    timer_servos.speed_mode      = LEDC_LOW_SPEED_MODE;
    timer_servos.duty_resolution = LEDC_TIMER_14_BIT;
    timer_servos.timer_num       = LEDC_TIMER_1;
    timer_servos.freq_hz         = 50;
    timer_servos.clk_cfg         = LEDC_AUTO_CLK;
    ESP_ERROR_CHECK(ledc_timer_config(&timer_servos));

    ledc_channel_config_t ch_vermelho = {};
    ch_vermelho.gpio_num   = PIN_SERVO_VERMELHO;
    ch_vermelho.speed_mode = LEDC_LOW_SPEED_MODE;
    ch_vermelho.channel    = LEDC_CHANNEL_1;
    ch_vermelho.timer_sel  = LEDC_TIMER_1;
    ch_vermelho.duty       = angulo_para_duty(ANGULO_REPOUSO);
    ch_vermelho.hpoint     = 0;
    ESP_ERROR_CHECK(ledc_channel_config(&ch_vermelho));

    ledc_channel_config_t ch_verde = {};
    ch_verde.gpio_num   = PIN_SERVO_VERDE;
    ch_verde.speed_mode = LEDC_LOW_SPEED_MODE;
    ch_verde.channel    = LEDC_CHANNEL_2;
    ch_verde.timer_sel  = LEDC_TIMER_1;
    ch_verde.duty       = angulo_para_duty(ANGULO_REPOUSO);
    ch_verde.hpoint     = 0;
    ESP_ERROR_CHECK(ledc_channel_config(&ch_verde));

    // 3. Barramento I2C do Sensor RGB TCS34725
    i2c_config_t i2c_conf = {};
    i2c_conf.mode = I2C_MODE_MASTER;
    i2c_conf.sda_io_num = I2C_MASTER_SDA_IO;
    i2c_conf.scl_io_num = I2C_MASTER_SCL_IO;
    i2c_conf.sda_pullup_en = GPIO_PULLUP_ENABLE;
    i2c_conf.scl_pullup_en = GPIO_PULLUP_ENABLE;
    i2c_conf.master.clk_speed = 100000;

    i2c_param_config(I2C_MASTER_NUM, &i2c_conf);
    i2c_driver_install(I2C_MASTER_NUM, i2c_conf.mode, 0, 0, 0);

    // Liga o sensor (PON + AEN) e configura tempo de integração (50ms) e ganho (16x)
    uint8_t cmd_enable[2] = {0x80 | 0x00, 0x03};
    esp_err_t ret = i2c_master_write_to_device(I2C_MASTER_NUM, TCS34725_ADDR, cmd_enable, 2, pdMS_TO_TICKS(100));
    if (ret == ESP_OK) {
        // Tempo de integração ~50ms (0xEB) para leitura mais estável
        uint8_t cmd_atime[2] = {0x80 | 0x01, 0xEB};
        i2c_master_write_to_device(I2C_MASTER_NUM, TCS34725_ADDR, cmd_atime, 2, pdMS_TO_TICKS(100));

        // Ganho 16x (0x02) para aumentar o alcance de leitura
        uint8_t cmd_gain[2] = {0x80 | 0x0F, 0x02};
        i2c_master_write_to_device(I2C_MASTER_NUM, TCS34725_ADDR, cmd_gain, 2, pdMS_TO_TICKS(100));

        ESP_LOGI(TAG, "Sensor TCS34725 inicializado com ganho 16x e 50ms!");
    } else {
        ESP_LOGE(TAG, "Falha ao comunicar com TCS34725 (verifique SDA=8, SCL=9)");
    }
}

// ============================================================================
// COMUNICAÇÃO AWS IOT CORE (MQTT SEGURO)
// ============================================================================
static void sincronizar_dados(void) {
    if (mqtt_client != NULL) {
        cJSON *root = cJSON_CreateObject();
        cJSON_AddNumberToObject(root, "vermelhas", cont_vermelho);
        cJSON_AddNumberToObject(root, "verdes", cont_verde);
        cJSON_AddBoolToObject(root, "status", esteira_ligada);
        char *json_str = cJSON_PrintUnformatted(root);

        esp_mqtt_client_publish(mqtt_client, TOPIC_PUB_STATUS, json_str, 0, 1, 0);

        free(json_str);
        cJSON_Delete(root);
    }
}

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;

    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "Conectado ao AWS IoT Core!");
            esp_mqtt_client_subscribe(mqtt_client, TOPIC_SUB_COMANDO, 1);
            sincronizar_dados();
            break;

        case MQTT_EVENT_DATA: {
            char payload[128] = {0};
            int len = event->data_len < (int)sizeof(payload) - 1 ? event->data_len : (int)sizeof(payload) - 1;
            memcpy(payload, event->data, len);
            ESP_LOGI(TAG, "Comando recebido do Flutter: %s", payload);

            cJSON *json = cJSON_Parse(payload);
            if (json) {
                cJSON *acao = cJSON_GetObjectItem(json, "acao");
                if (cJSON_IsString(acao)) {
                    if (strcmp(acao->valuestring, "LIGAR") == 0) {
                        esteira_ligada = true;
                        ESP_LOGI(TAG, "Esteira LIGADA pelo app");
                    } else if (strcmp(acao->valuestring, "DESLIGAR") == 0) {
                        esteira_ligada = false;
                        ESP_LOGI(TAG, "Esteira DESLIGADA pelo app");
                    } else if (strcmp(acao->valuestring, "ZERAR") == 0) {
                        cont_vermelho = 0;
                        cont_verde = 0;
                        ESP_LOGI(TAG, "Contadores ZERADOS pelo app");
                    }
                    sincronizar_dados();
                }
                cJSON_Delete(json);
            }
            break;
        }
        default:
            break;
    }
}

static void init_aws_mqtt(void) {
    esp_mqtt_client_config_t mqtt_cfg = {};
    mqtt_cfg.broker.address.uri = AWS_IOT_ENDPOINT;
    mqtt_cfg.broker.verification.certificate = (const char *)aws_root_ca_pem_start;
    mqtt_cfg.credentials.client_id = CLIENT_ID;
    mqtt_cfg.credentials.authentication.certificate = (const char *)certificate_pem_crt_start;
    mqtt_cfg.credentials.authentication.key = (const char *)private_pem_key_start;

    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(mqtt_client, (esp_mqtt_event_id_t)ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(mqtt_client);
}

// ============================================================================
// WI-FI NÃO BLOQUEANTE (CONECTA EM SEGUNDO PLANO SEM TRAVAR A ESTEIRA)
// ============================================================================
static void wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "Wi-Fi CONECTADO! IP: " IPSTR, IP2STR(&event->ip_info.ip));
        if (mqtt_client == NULL) {
            init_aws_mqtt();
        }
    }
}

static void init_wifi(void) {
    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);

    esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL);

    wifi_config_t wifi_config = {};
    strcpy((char *)wifi_config.sta.ssid, WIFI_SSID);
    strcpy((char *)wifi_config.sta.password, WIFI_PASS);

    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    esp_wifi_start();
}

// ============================================================================
// TAREFA DE LEITURA DO SENSOR DE COR E ACIONAMENTO DOS SERVOS
// ============================================================================
static void ler_sensor_cor_task(void *pvParameters) {
    uint8_t reg = 0x80 | 0x20 | 0x14; // Bit 0x20 ativa auto-incremento de leitura (C, R, G, B)
    uint8_t data[8];

    while (1) {
        esp_err_t ret = i2c_master_write_read_device(I2C_MASTER_NUM, TCS34725_ADDR, &reg, 1, data, 8, pdMS_TO_TICKS(100));
        if (ret == ESP_OK) {
            uint16_t c = (data[1] << 8) | data[0];
            uint16_t r = (data[3] << 8) | data[2];
            uint16_t g = (data[5] << 8) | data[4];
            uint16_t b = (data[7] << 8) | data[6];

            float soma = (float)(r + g + b);
            float pct_r = (soma > 0) ? ((float)r / soma) : 0.0f;
            float pct_g = (soma > 0) ? ((float)g / soma) : 0.0f;
            float pct_b = (soma > 0) ? ((float)b / soma) : 0.0f;

            // Log contínuo desativado para o Monitor Serial só imprimir quando detectar uma tampinha
            // ESP_LOGI(TAG, "RGB -> Clear: %u | R: %u (%.0f%%) | G: %u (%.0f%%) | B: %u (%.0f%%) | Esteira: %s",
            //          c, r, pct_r * 100, g, pct_g * 100, b, pct_b * 100, esteira_ligada ? "LIGADA" : "PARADA");

            if (esteira_ligada && c > 120 && soma > 0) {
                // 1. Vermelho forte (>55% e vantagem de 20% sobre G e B para ignorar luz branca)
                if (pct_r > 0.55f && (pct_r - pct_g) > 0.20f && (pct_r - pct_b) > 0.20f) {
                    ESP_LOGI(TAG, ">>> Tampinha VERMELHA detectada! (R:%.0f%%) Total: %d",
                             pct_r * 100, cont_vermelho + 1);
                    cont_vermelho++;
                    sincronizar_dados();
                    // Servo vermelho aguarda 8000 ms (8s), abre 90°, segura 5s e volta para 0°
                    agendar_servo(LEDC_CHANNEL_1, 8000, "servo_red");
                    vTaskDelay(pdMS_TO_TICKS(3500));
                }
                // 2. Verde domina mais de 36% e abre vantagem de 5% sobre R e B
                else if (pct_g > 0.36f && (pct_g - pct_r) > 0.05f && (pct_g - pct_b) > 0.05f) {
                    ESP_LOGI(TAG, ">>> Tampinha VERDE detectada! (G:%.0f%%) Total: %d",
                             pct_g * 100, cont_verde + 1);
                    cont_verde++;
                    sincronizar_dados();
                    // Servo verde aguarda 4000 ms (4s), abre 90°, segura 5s e volta para 0°
                    agendar_servo(LEDC_CHANNEL_2, 4000, "servo_green");
                    vTaskDelay(pdMS_TO_TICKS(3500));
                }
            }
        } else {
            ESP_LOGW(TAG, "Erro na leitura I2C do sensor TCS34725");
        }

        vTaskDelay(pdMS_TO_TICKS(70)); // Leitura mais rápida para acompanhar a esteira
    }
}

// ============================================================================
// FUNÇÃO PRINCIPAL (APP_MAIN)
// ============================================================================
extern "C" void app_main(void) {
    nvs_flash_init();
    init_hardware();

    // 1. Inicia imediatamente a tarefa do motor (esteira já começa rodando devagar)
    xTaskCreate(motor_esteira_task, "motor_esteira", 2048, NULL, 6, NULL);

    // 2. Inicia Wi-Fi e AWS em segundo plano
    init_wifi();

    // 3. Inicia a leitura contínua do sensor RGB e controle dos servos
    xTaskCreate(ler_sensor_cor_task, "sensor_cor", 4096, NULL, 5, NULL);

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}