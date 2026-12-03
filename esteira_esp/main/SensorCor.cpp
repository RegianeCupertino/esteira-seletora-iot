#include "SensorCor.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cstdio>

static const char *TAG = "SENSOR_COR";

// Pinos I2C (confira se no seu circuito atual estão nos GPIOs 4/5 ou 8/9)
#define I2C_MASTER_NUM     I2C_NUM_0
#define I2C_MASTER_SDA_IO  GPIO_NUM_4
#define I2C_MASTER_SCL_IO  GPIO_NUM_5
#define I2C_MASTER_FREQ_HZ 100000

// Registradores do TCS34725
#define TCS34725_ADDR        0x29
#define TCS34725_COMMAND_BIT 0x80
#define TCS34725_ENABLE      0x00
#define TCS34725_ATIME       0x01
#define TCS34725_CONTROL     0x0F
#define TCS34725_ID          0x12
#define TCS34725_CDATAL      0x14

static esp_err_t escrever_reg(uint8_t reg, uint8_t valor) {
    uint8_t data[2] = { (uint8_t)(TCS34725_COMMAND_BIT | reg), valor };
    return i2c_master_write_to_device(I2C_MASTER_NUM, TCS34725_ADDR, data, sizeof(data), pdMS_TO_TICKS(100));
}

SensorCor::SensorCor() {}

void SensorCor::iniciar() {
    i2c_config_t conf = {};
    conf.mode = I2C_MODE_MASTER;
    conf.sda_io_num = I2C_MASTER_SDA_IO;
    conf.scl_io_num = I2C_MASTER_SCL_IO;
    conf.sda_pullup_en = GPIO_PULLUP_ENABLE;
    conf.scl_pullup_en = GPIO_PULLUP_ENABLE;
    conf.master.clk_speed = I2C_MASTER_FREQ_HZ;

    i2c_param_config(I2C_MASTER_NUM, &conf);
    i2c_driver_install(I2C_MASTER_NUM, conf.mode, 0, 0, 0);

    // Verifica comunicação com o chip TCS34725
    uint8_t cmd_id = TCS34725_COMMAND_BIT | TCS34725_ID;
    uint8_t id = 0;
    if (i2c_master_write_read_device(I2C_MASTER_NUM, TCS34725_ADDR, &cmd_id, 1, &id, 1, pdMS_TO_TICKS(100)) == ESP_OK) {
        ESP_LOGI(TAG, "TCS34725 encontrado! ID = 0x%02X", id);
    } else {
        ESP_LOGE(TAG, "TCS34725 nao respondeu no I2C (verifique SDA, SCL, VIN=3V3, GND).");
        return;
    }

    // Configura tempo de integração (~50ms) e ganho (4x)
    escrever_reg(TCS34725_ATIME, 0xEB);
    escrever_reg(TCS34725_CONTROL, 0x01);

    // Liga oscilador (PON) e ativa o ADC RGBC (AEN)
    escrever_reg(TCS34725_ENABLE, 0x01);
    vTaskDelay(pdMS_TO_TICKS(10));
    escrever_reg(TCS34725_ENABLE, 0x03);
}

const char* SensorCor::identificarCor() {
    uint8_t cmd = TCS34725_COMMAND_BIT | TCS34725_CDATAL;
    uint8_t buf[8] = {0};

    // Leitura simultânea dos 4 canais (C, R, G, B) garante precisão com objeto em movimento
    if (i2c_master_write_read_device(I2C_MASTER_NUM, TCS34725_ADDR, &cmd, 1, buf, 8, pdMS_TO_TICKS(100)) != ESP_OK) {
        return "Erro_I2C";
    }

    uint16_t c = (uint16_t)(buf[1] << 8) | buf[0];
    uint16_t r = (uint16_t)(buf[3] << 8) | buf[2];
    uint16_t g = (uint16_t)(buf[5] << 8) | buf[4];
    uint16_t b = (uint16_t)(buf[7] << 8) | buf[6];

    uint32_t soma = (uint32_t)r + g + b;

    // Ignora se não houver objeto próximo ou se a soma for zero
    if (c < 180 || soma == 0) {
        return "Nenhuma";
    }

    // Calcula a participação percentual de cada canal (0.0 a 1.0)
    float pct_r = (float)r / (float)soma;
    float pct_g = (float)g / (float)soma;
    float pct_b = (float)b / (float)soma;

    // Imprime valores absolutos e percentuais para facilitar ajuste fino
    printf("RGBC -> R:%u (%.0f%%) | G:%u (%.0f%%) | B:%u (%.0f%%) | C:%u\n",
           r, pct_r * 100.0f, g, pct_g * 100.0f, b, pct_b * 100.0f, c);

    // 1. Detecta VERMELHO (costuma passar de 45% facilmente)
    if (pct_r > 0.45f && pct_r > pct_g && pct_r > pct_b) {
        return "V";
    }

    // 2. Detecta VERDE (no TCS34725 o verde fica entre 37% e 55%, vencendo R e B)
    // A margem de +0.03f evita falso positivo em objetos brancos/cinzas (onde R≈G≈B≈33%)
    if (pct_g > 0.37f && pct_g > (pct_r + 0.03f) && pct_g > (pct_b + 0.03f)) {
        return "G";
    }

    // 3. Detecta AZUL
    if (pct_b > 0.40f && pct_b > pct_r && pct_b > pct_g) {
        return "A";
    }

    return "Nenhuma";
}