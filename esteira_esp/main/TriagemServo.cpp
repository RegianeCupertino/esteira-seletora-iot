#include "TriagemServo.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

int TriagemServo::_proximoCanal = 0;
static bool timerConfigurado = false;

TriagemServo::TriagemServo(gpio_num_t pino) {
    _pino = pino;
    _canal = static_cast<ledc_channel_t>(_proximoCanal);
    _proximoCanal++;
}

uint32_t TriagemServo::anguloParaDuty(int angulo) {
    if (angulo < 0) angulo = 0;
    if (angulo > 180) angulo = 180;

    // Servo padrão 50Hz (período = 20.000us) | 0° = 500us | 90° = 1500us | 180° = 2500us
    uint32_t pulsoUs = 500 + ((angulo * 2000) / 180);
    return (pulsoUs * 8192) / 20000;
}

void TriagemServo::iniciar() {
    if (!timerConfigurado) {
        ledc_timer_config_t timer_conf = {};
        timer_conf.speed_mode       = LEDC_LOW_SPEED_MODE;
        timer_conf.timer_num        = LEDC_TIMER_0;
        timer_conf.duty_resolution  = LEDC_TIMER_13_BIT;
        timer_conf.freq_hz          = 50;
        timer_conf.clk_cfg          = LEDC_AUTO_CLK;
        ledc_timer_config(&timer_conf);
        timerConfigurado = true;
    }

    ledc_channel_config_t channel_conf = {};
    channel_conf.speed_mode     = LEDC_LOW_SPEED_MODE;
    channel_conf.channel        = _canal;
    channel_conf.timer_sel      = LEDC_TIMER_0;
    channel_conf.intr_type      = LEDC_INTR_DISABLE;
    channel_conf.gpio_num       = _pino;
    channel_conf.duty           = anguloParaDuty(0); // Inicia travado em 0°
    channel_conf.hpoint         = 0;
    ledc_channel_config(&channel_conf);
}

void TriagemServo::moverAngulo(int angulo) {
    ledc_set_duty(LEDC_LOW_SPEED_MODE, _canal, anguloParaDuty(angulo));
    ledc_update_duty(LEDC_LOW_SPEED_MODE, _canal);
}

void TriagemServo::acionar90Graus() {
    moverAngulo(90);                  // Gira exatamente 90 graus para desviar
    vTaskDelay(pdMS_TO_TICKS(600));   // Aguarda 0,6s para a peça sair da esteira
    moverAngulo(0);                   // Retorna à posição inicial (0 graus)
    vTaskDelay(pdMS_TO_TICKS(300));
}