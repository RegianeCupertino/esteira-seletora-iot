#include "MotorEsteira.h"

namespace {
constexpr ledc_mode_t MOTOR_LEDC_MODE = LEDC_LOW_SPEED_MODE;
constexpr ledc_timer_t MOTOR_LEDC_TIMER = LEDC_TIMER_1;
constexpr ledc_channel_t MOTOR_LEDC_CHANNEL = LEDC_CHANNEL_2;
} // namespace

MotorEsteira::MotorEsteira(gpio_num_t pinIN1, gpio_num_t pinIN2, gpio_num_t pinEN) {
    _pinIN1 = pinIN1;
    _pinIN2 = pinIN2;
    _pinEN = pinEN;
}

void MotorEsteira::iniciar() {
    gpio_reset_pin(_pinIN1);
    gpio_set_direction(_pinIN1, GPIO_MODE_OUTPUT);

    gpio_reset_pin(_pinIN2);
    gpio_set_direction(_pinIN2, GPIO_MODE_OUTPUT);

    if (_pinEN != GPIO_NUM_NC) {
        gpio_reset_pin(_pinEN);

        ledc_timer_config_t ledc_timer = {};
        ledc_timer.speed_mode = MOTOR_LEDC_MODE;
        ledc_timer.duty_resolution = LEDC_TIMER_8_BIT;
        ledc_timer.timer_num = MOTOR_LEDC_TIMER;
        ledc_timer.freq_hz = 1000;
        ledc_timer.clk_cfg = LEDC_AUTO_CLK;
        ledc_timer.deconfigure = false;
        ledc_timer_config(&ledc_timer);

        ledc_channel_config_t ledc_channel = {};
        ledc_channel.gpio_num = _pinEN;
        ledc_channel.speed_mode = MOTOR_LEDC_MODE;
        ledc_channel.channel = MOTOR_LEDC_CHANNEL;
        ledc_channel.intr_type = LEDC_INTR_DISABLE;
        ledc_channel.timer_sel = MOTOR_LEDC_TIMER;
        ledc_channel.duty = 0;
        ledc_channel.hpoint = 0;
        ledc_channel.flags.output_invert = 0;
        ledc_channel_config(&ledc_channel);
    }

    parar();
}

void MotorEsteira::girar(uint32_t velocidade) {
    if (velocidade > 255U) {
        velocidade = 255U;
    }

    gpio_set_level(_pinIN1, 1);
    gpio_set_level(_pinIN2, 0);

    if (_pinEN != GPIO_NUM_NC) {
        ledc_set_duty(MOTOR_LEDC_MODE, MOTOR_LEDC_CHANNEL, velocidade);
        ledc_update_duty(MOTOR_LEDC_MODE, MOTOR_LEDC_CHANNEL);
    }
}

void MotorEsteira::parar() {
    gpio_set_level(_pinIN1, 0);
    gpio_set_level(_pinIN2, 0);

    if (_pinEN != GPIO_NUM_NC) {
        ledc_set_duty(MOTOR_LEDC_MODE, MOTOR_LEDC_CHANNEL, 0);
        ledc_update_duty(MOTOR_LEDC_MODE, MOTOR_LEDC_CHANNEL);
    }
}