#include "Patterns.h"

// Рассчитывает плавное увеличение и уменьшение яркости со сдвигом между светодиодами
void CalculateWave(LedFrame& frame, const ControllerState& state, uint32_t elapsedMs) {
  const uint32_t period = state.periodMs;
  const uint32_t halfPeriod = period / 2;

  for (uint8_t i = 0; i < LED_COUNT; ++i) {
    // Учитываем направление движения волны
    uint8_t index = state.reverse ? LED_COUNT - 1 - i : i;

    uint32_t offset = index * period / LED_COUNT;
    uint32_t phase = (elapsedMs % period + period - offset) % period;

    uint32_t level;

    // В первой половине периода яркость растет, во второй уменьшается
    if (phase <= halfPeriod) {
      level = (phase * MAX_LED_LEVEL + halfPeriod / 2) / halfPeriod;
    } else {
      const uint32_t fallPeriod = period - halfPeriod;

      level = ((period - phase) * MAX_LED_LEVEL + fallPeriod / 2) / fallPeriod;
    }

    frame.levels[i] = level * state.brightness / 100;
  }
}

// Рассчитывает поочередное включение двух групп по четыре светодиода
// Продолжительность каждой части цикла задается отдельно
void CalculateGroups(LedFrame& frame, const ControllerState& state, uint32_t elapsedMs) {
  const uint32_t period = state.group1PeriodMs + state.group2PeriodMs;

  const uint32_t phase = elapsedMs % period;

  bool firstGroup = phase < state.group1PeriodMs;

  // При обратном направлении меняем группы местами
  if (state.reverse)
    firstGroup = !firstGroup;

  const uint8_t level = MAX_LED_LEVEL * state.brightness / 100;

  for (uint8_t i = 0; i < LED_COUNT; ++i) {
    bool active = (i < LED_COUNT / 2) == firstGroup;

    frame.levels[i] = active ? level : 0;
  }
}

// Рассчитывает движение окна заданной ширины по кольцу светодиодов
void CalculateSlidingWindow(LedFrame& frame, const ControllerState& state, uint32_t elapsedMs) {
  const uint32_t phase = elapsedMs % state.periodMs;

  const uint8_t position = phase * LED_COUNT / state.periodMs;

  const uint8_t level = MAX_LED_LEVEL * state.brightness / 100;

  // Очищаем кадр перед заполнением окна
  for (uint8_t i = 0; i < LED_COUNT; ++i) {
    frame.levels[i] = 0;
  }

  for (uint8_t i = 0; i < state.windowWidth; ++i) {
    uint8_t index = (position + i) % LED_COUNT;

    if (state.reverse) {
      index = LED_COUNT - 1 - index;
    }

    frame.levels[index] = level;
  }
}

// Рассчитывает встречное движение двух групп по два светодиода
// Группы сближаются в центре, затем расходятся к краям
void CalculateCollision(LedFrame& frame, const ControllerState& state, uint32_t elapsedMs) {
  constexpr uint8_t GROUP_SIZE = 2;

  const uint32_t phase = elapsedMs % state.periodMs;

  uint8_t step = phase * 4 / state.periodMs;

  // При обратном направлении сдвигаем цикл на половину периода
  if (state.reverse) {
    step = (step + 2) % 4;
  }

  const uint8_t offset = step <= 2 ? step : 4 - step;

  const uint8_t level = MAX_LED_LEVEL * state.brightness / 100;

  // Очищаем кадр перед заполнением двух групп
  for (uint8_t i = 0; i < LED_COUNT; ++i) {
    frame.levels[i] = 0;
  }

  for (uint8_t i = 0; i < GROUP_SIZE; ++i) {
    uint8_t leftIndex = offset + i;
    uint8_t rightIndex = LED_COUNT - 1 - offset - i;

    frame.levels[leftIndex] = level;
    frame.levels[rightIndex] = level;
  }
}

// Формирует световой код ошибки по битам faultCode
// Установленный бит включает соответствующий светодиод на максимальную яркость
void CalculateFaultPattern(LedFrame& frame, uint8_t faultCode) {
  for (uint8_t i = 0; i < LED_COUNT; ++i) {
    const bool active = (faultCode & (1U << i)) != 0;

    frame.levels[i] = active ? MAX_LED_LEVEL : 0;
  }
}