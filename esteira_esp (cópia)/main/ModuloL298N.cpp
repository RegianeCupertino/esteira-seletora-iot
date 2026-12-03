#include "ModuloL298N.h"

ModuloL298N::ModuloL298N(gpio_num_t pinIn1,
                           gpio_num_t pinIn2,
                           gpio_num_t pinEna,
                           ledc_timer_t timer,
                           ledc_channel_t channel,
                           uint32_t freqHz,
                           ledc_timer_bit_t resolution)
    : _pinIn1(pinIn1),
      _pinIn2(pinIn2),
      _pinEna(pinEna),
      _timer(timer),
      _channel(channel),
      _freqHz(freqHz),
      _resolution(resolution),
      _maxDuty((1U << static_cast<uint32_t>(resolution)) - 1U),
      _habilitado(false),
      _velocidadePct(0),
      _direcao(DirecaoMotor::PARADO) {}

bool ModuloL298N::inicializar() {
    gpio_reset_pin(_pinIn1);
    gpio_reset_pin(_pinIn2);

    gpio_config_t ioConf = {};
    ioConf.pin_bit_mask = (1ULL << _pinIn1) | (1ULL << _pinIn2);
    ioConf.mode = GPIO_MODE_OUTPUT;
    ioConf.pull_up_en = GPIO_PULLUP_DISABLE;
    ioConf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    ioConf.intr_type = GPIO_INTR_DISABLE;

    if (gpio_config(&ioConf) != ESP_OK) {
        return false;
    }

    gpio_set_level(_pinIn1, 0);
    gpio_set_level(_pinIn2, 0);

    if (_pinEna != GPIO_NUM_NC) {
        gpio_reset_pin(_pinEna);

        ledc_timer_config_t pwmTimer = {};
        pwmTimer.speed_mode = LEDC_LOW_SPEED_MODE;
        pwmTimer.duty_resolution = _resolution;
        pwmTimer.timer_num = _timer;
        pwmTimer.freq_hz = _freqHz;
        pwmTimer.clk_cfg = LEDC_AUTO_CLK;
        pwmTimer.deconfigure = false;

        if (ledc_timer_config(&pwmTimer) != ESP_OK) {
            return false;
        }

        // Ordem exata dos campos no ESP-IDF v5.2.6
        ledc_channel_config_t pwmChannel = {};
        pwmChannel.gpio_num = _pinEna;
        pwmChannel.speed_mode = LEDC_LOW_SPEED_MODE;
        pwmChannel.channel = _channel;
        pwmChannel.intr_type = LEDC_INTR_DISABLE;
        pwmChannel.timer_sel = _timer;
        pwmChannel.duty = 0;
        pwmChannel.hpoint = 0;
        pwmChannel.flags.output_invert = 0;

        if (ledc_channel_config(&pwmChannel) != ESP_OK) {
            return false;
        }
    }

    _habilitado = true;
    _velocidadePct = 0;
    _direcao = DirecaoMotor::PARADO;
    aplicarPwmInterno();
    return true;
}

void ModuloL298N::aplicarPwmInterno() {
    if (_pinEna == GPIO_NUM_NC) {
        return;
    }

    uint8_t efetiva = _habilitado ? _velocidadePct : 0;
    if (efetiva > 100) {
        efetiva = 100;
    }

    uint32_t duty = (_maxDuty * efetiva) / 100U;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, _channel, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, _channel);
}

void ModuloL298N::habilitar(bool ativo) {
    _habilitado = ativo;
    aplicarPwmInterno();
}

void ModuloL298N::definirVelocidade(uint8_t percentual) {
    _velocidadePct = (percentual > 100) ? 100 : percentual;
    aplicarPwmInterno();
}

void ModuloL298N::mover(DirecaoMotor direcao, uint8_t percentual) {
    _direcao = direcao;
    _velocidadePct = (percentual > 100) ? 100 : percentual;

    switch (_direcao) {
        case DirecaoMotor::HORARIO:
            gpio_set_level(_pinIn1, 1);
            gpio_set_level(_pinIn2, 0);
            aplicarPwmInterno();
            break;

        case DirecaoMotor::ANTI_HORARIO:
            gpio_set_level(_pinIn1, 0);
            gpio_set_level(_pinIn2, 1);
            aplicarPwmInterno();
            break;

        case DirecaoMotor::FREIO:
            gpio_set_level(_pinIn1, 1);
            gpio_set_level(_pinIn2, 1);
            aplicarPwmInterno();
            break;

        case DirecaoMotor::PARADO:
        default:
            parar();
            break;
    }
}

void ModuloL298N::parar() {
    _direcao = DirecaoMotor::PARADO;
    _velocidadePct = 0;
    gpio_set_level(_pinIn1, 0);
    gpio_set_level(_pinIn2, 0);
    aplicarPwmInterno();
}

void ModuloL298N::frear() {
    mover(DirecaoMotor::FREIO, _velocidadePct);
}

DirecaoMotor ModuloL298N::direcaoAtual() const {
    return _direcao;
}

uint8_t ModuloL298N::velocidadeAtual() const {
    return _velocidadePct;
}

bool ModuloL298N::estaHabilitado() const {
    return _habilitado;
}