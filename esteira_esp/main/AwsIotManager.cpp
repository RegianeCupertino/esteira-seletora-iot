#include "AwsIotManager.h"
#include "mqtt_client.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include <cstring>
#include <cstdio>

static const char *TAG = "AWS_IOT";
static esp_mqtt_client_handle_t client = nullptr;
static bool mqtt_conectado = false;
static EventGroupHandle_t s_wifi_event_group;
#define WIFI_CONNECTED_BIT BIT0

#define AWS_ENDPOINT "mqtts://a1a2p8bifpag76-ats.iot.us-east-1.amazonaws.com:8883"
#define TOPICO_TAMPAS "esteira/tampas"

extern const uint8_t aws_root_ca_pem_start[] asm("_binary_AmazonRootCA1_pem_start");
extern const uint8_t client_cert_pem_start[] asm("_binary_certificate_pem_crt_start");
extern const uint8_t client_key_pem_start[]  asm("_binary_private_pem_key_start");

static void wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "Wi-Fi desconectado, reconectando...");
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "Wi-Fi conectado! IP: " IPSTR, IP2STR(&event->ip_info.ip));
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

void AwsIotManager::iniciarWiFi(const char* ssid, const char* senha) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }

    s_wifi_event_group = xEventGroupCreate();
    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);

    esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, nullptr, nullptr);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, nullptr, nullptr);

    wifi_config_t wifi_config = {};
    strncpy((char*)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid));
    strncpy((char*)wifi_config.sta.password, senha, sizeof(wifi_config.sta.password));

    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    esp_wifi_start();

    ESP_LOGI(TAG, "Aguardando conexao Wi-Fi...");
    xEventGroupWaitBits(s_wifi_event_group, WIFI_CONNECTED_BIT, pdFALSE, pdFALSE, portMAX_DELAY);
}

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    if (event_id == MQTT_EVENT_CONNECTED) {
        ESP_LOGI(TAG, "Conectado ao AWS IoT Core!");
        mqtt_conectado = true;
    } else if (event_id == MQTT_EVENT_DISCONNECTED) {
        ESP_LOGW(TAG, "Desconectado do AWS IoT Core.");
        mqtt_conectado = false;
    }
}

void AwsIotManager::iniciarMqtt() {
    esp_mqtt_client_config_t mqtt_cfg = {};
    mqtt_cfg.broker.address.uri = AWS_ENDPOINT;
    mqtt_cfg.broker.verification.certificate = (const char *)aws_root_ca_pem_start;
    mqtt_cfg.credentials.client_id = "ESP32S3_esteira";
    mqtt_cfg.credentials.authentication.certificate = (const char *)client_cert_pem_start;
    mqtt_cfg.credentials.authentication.key = (const char *)client_key_pem_start;

    client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(client, (esp_mqtt_event_id_t)ESP_EVENT_ANY_ID, mqtt_event_handler, nullptr);
    esp_mqtt_client_start(client);
}

void AwsIotManager::publicarContagem(int totalTampas, int vermelho, int azul, const char* corAtual) {
    if (!mqtt_conectado || client == nullptr) {
        ESP_LOGW(TAG, "MQTT ainda desconectado, envio ignorado.");
        return;
    }

    char payload[160];
    snprintf(payload, sizeof(payload),
             "{\"tampas_passadas\": %d, \"vermelho\": %d, \"azul\": %d, \"cor\": \"%s\"}",
             totalTampas, vermelho, azul, corAtual);

    int msg_id = esp_mqtt_client_publish(client, TOPICO_TAMPAS, payload, 0, 1, 0);
    ESP_LOGI(TAG, "Publicado na AWS (id=%d): %s", msg_id, payload);
}
