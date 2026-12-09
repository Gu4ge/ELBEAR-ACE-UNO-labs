#include "LedDriver.h"

// Формирует маску включенных светодиодов для текущей фазы ШИМ
// Светодиод включен, пока номер фазы меньше его уровня яркости
// Код функции размещается в оперативной памяти
uint8_t __attribute__((section(".ram_text"))) CalculatePwmMask(const LedFrame& frame, uint8_t phase) {
  // Приводим номер фазы к диапазону от 0 до PWM_PHASE_COUNT - 1
  phase %= PWM_PHASE_COUNT;

  uint8_t mask = 0;

  for (uint8_t i = 0; i < LED_COUNT; ++i) {
    if (phase < frame.levels[i]) {
      mask |= (1U << i);
    }
  }

  return mask;
}