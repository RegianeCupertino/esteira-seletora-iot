#pragma once
#include "driver/gpio.h"
#include "driver/ledc.h"
#include <stdint.h>

class MotorEsteira {
  public:
    MotorEsteira(gpio_num_t pinIN1, gpio_num_t pinIN2, gpio_num_t pinEN);
    void iniciar();
    void girar(uint32_t velocidade);
    void parar();

  private:
    gpio_num_t _pinIN1, _pinIN2, _pinEN;
};