#pragma once
#include "driver/i2c.h"

class SensorCor {
  public:
    SensorCor();
    void iniciar();
    const char* identificarCor();
};