#pragma once
#include "sim.h"

void inputInit();
void inputPoll(float dt);          // buttons, tilt, shake heat (core 1, once per rendered frame)
uint8_t inputImuAddr();            // 0 if the QMI8658 was not found
