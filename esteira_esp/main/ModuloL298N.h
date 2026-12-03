#pragma once

#include <cstdint>
#include "driver/gpio.h"
#include "driver/ledc.h"

enum class DirecaoMotor {
    PARADO,
    HORARIO,
    ANTI_HORARIO,
    FREIO
};

class ModuloL298N {
public:
    ModuloL298N(gpio_num_t pinIn1,
                gpio_num_t pinIn2,
                gpio_num_t pinEna = GPIO_NUM_NC,
                ledc_timer_t timer = LEDC_TIMER_0,
                ledc_channel_t channel = LEDC_CHANNEL_0,
                uint32_t freqHz = 1000,
                ledc_timer_bit_t resolution = LEDC_TIMER_10_BIT);

    bool inicializar();
    void habilitar(bool ativo);
    void definirVelocidade(uint8_t percentual);
    void mover(DirecaoMotor direcao, uint8_t percentual);
    void parar();
    void frear();

    DirecaoMotor direcaoAtual() const;
    uint8_t velocidadeAtual() const;
    bool estaHabilitado() const;

private:
    gpio_num_t _pinIn1;
    gpio_num_t _pinIn2;
    gpio_num_t _pinEna;
    ledc_timer_t _timer;
    ledc_channel_t _channel;
    uint32_t _freqHz;
    ledc_timer_bit_t _resolution;
    uint32_t _maxDuty;

    bool _habilitado;
    uint8_t _velocidadePct;
    DirecaoMotor _direcao;

    void aplicarPwmInterno();
};