#pragma once

#include <stdint.h>

#include "Config.h"
#include "Types.h"

// Количество фаз в одном периоде ШИМ
// При MAX_LED_LEVEL = 31
constexpr uint8_t PWM_PHASE_COUNT = MAX_LED_LEVEL;

// Формирует маску включенных светодиодов для текущей фазы ШИМ
uint8_t CalculatePwmMask(const LedFrame& frame, uint8_t phase);