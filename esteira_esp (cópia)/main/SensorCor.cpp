#include "SensorCor.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cstdio>

static const char *TAG = "SENSOR_COR";

// Pinos I2C (ligue SDA no GPIO 4 e SCL no GPIO 5)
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

static uint16_t ler_16bits(uint8_t reg) {
    uint8_t cmd = TCS34725_COMMAND_BIT | reg;
    uint8_t buf[2] = {0, 0};
    if (i2c_master_write_read_device(I2C_MASTER_NUM, TCS34725_ADDR, &cmd, 1, buf, 2, pdMS_TO_TICKS(100)) != ESP_OK) {
        return 0;
    }
    return (uint16_t)(buf[1] << 8) | buf[0];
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
        ESP_LOGE(TAG, "TCS34725 nao respondeu no I2C (verifique SDA=GPIO4, SCL=GPIO5, VIN=3V3, GND).");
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
    uint16_t c = ler_16bits(TCS34725_CDATAL);
    uint16_t r = ler_16bits(TCS34725_CDATAL + 2);
    uint16_t g = ler_16bits(TCS34725_CDATAL + 4);
    uint16_t b = ler_16bits(TCS34725_CDATAL + 6);

    // Imprime leitura no Monitor Serial para acompanhar aproximação da tampa
    printf("RGBC -> R:%u G:%u B:%u C:%u\n", r, g, b, c);

    // Ignora se não houver objeto próximo (luminosidade muito baixa)
    if (c < 150) {
        return "Nenhuma";
    }

    // Detecta Vermelho dominante
    if (r > (g * 1.4) && r > (b * 1.4)) {
        return "V";
    }

    // Detecta Azul dominante
    if (b > (r * 1.3) && b > (g * 1.1)) {
        return "A";
    }

    return "Nenhuma";
}