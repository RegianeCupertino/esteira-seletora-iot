#pragma once
#include "driver/gpio.h"

class InterfaceLCD {
  public:
    InterfaceLCD(gpio_num_t rs, gpio_num_t en, gpio_num_t d4, gpio_num_t d5, gpio_num_t d6, gpio_num_t d7);
    void iniciar();
    void exibir(const char* mensagem);
  private:
    gpio_num_t _rs, _en, _d4, _d5, _d6, _d7;
    void pulso();
    void enviar4Bits(uint8_t valor, uint32_t modo_rs);
};