#include "InterfaceLCD.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

InterfaceLCD::InterfaceLCD(gpio_num_t rs, gpio_num_t en, gpio_num_t d4, gpio_num_t d5, gpio_num_t d6, gpio_num_t d7) {
    _rs = rs; _en = en; _d4 = d4; _d5 = d5; _d6 = d6; _d7 = d7;
}

void InterfaceLCD::iniciar() {
    gpio_num_t pinos[] = {_rs, _en, _d4, _d5, _d6, _d7};
    for(int i=0; i<6; i++) {
        gpio_reset_pin(pinos[i]);
        gpio_set_direction(pinos[i], GPIO_MODE_OUTPUT);
        gpio_set_level(pinos[i], 0);
    }
    vTaskDelay(pdMS_TO_TICKS(50));
    enviar4Bits(0x03, 0); // Sequência de inicialização do HD44780
    vTaskDelay(pdMS_TO_TICKS(5));
    enviar4Bits(0x02, 0); // Modo 4 bits
    enviar4Bits(0x0C, 0); // Display ON
    enviar4Bits(0x01, 0); // Clear
}

void InterfaceLCD::pulso() {
    gpio_set_level(_en, 1);
    vTaskDelay(pdMS_TO_TICKS(1));
    gpio_set_level(_en, 0);
    vTaskDelay(pdMS_TO_TICKS(1));
}

void InterfaceLCD::enviar4Bits(uint8_t valor, uint32_t modo_rs) {
    gpio_set_level(_rs, modo_rs);
    gpio_set_level(_d4, (valor >> 4) & 1);
    gpio_set_level(_d5, (valor >> 5) & 1);
    gpio_set_level(_d6, (valor >> 6) & 1);
    gpio_set_level(_d7, (valor >> 7) & 1);
    pulso();
    gpio_set_level(_d4, valor & 1);
    gpio_set_level(_d5, (valor >> 1) & 1);
    gpio_set_level(_d6, (valor >> 2) & 1);
    gpio_set_level(_d7, (valor >> 3) & 1);
    pulso();
}

void InterfaceLCD::exibir(const char* mensagem) {
    enviar4Bits(0x01, 0); // Limpa tela
    while(*mensagem) {
        enviar4Bits(*mensagem++, 1); // Envia caracteres
    }
}