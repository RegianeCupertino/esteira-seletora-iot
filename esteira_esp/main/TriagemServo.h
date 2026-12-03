#ifndef TRIAGEM_SERVO_H
#define TRIAGEM_SERVO_H

#include "driver/gpio.h"
#include "driver/ledc.h"

class TriagemServo {
private:
    gpio_num_t _pino;
    ledc_channel_t _canal;
    static int _proximoCanal; // Aloca um canal PWM exclusivo para cada servo

    uint32_t anguloParaDuty(int angulo);

public:
    TriagemServo(gpio_num_t pino);
    void iniciar();
    void moverAngulo(int angulo);
    void acionar90Graus();
};

#endif