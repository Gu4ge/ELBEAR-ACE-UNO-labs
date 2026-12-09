#include <Arduino.h>
#include <Arduino_FreeRTOS.h>

#include "Hardware.h"
#include "LedDriver.h"
#include "Config.h"
#include "HardwareConfig.h"
#include "AsyncUartTx.h"
#include "Diagnostics.h"
#include "mik32_hal_timer16.h"
#include "mik32_hal_irq.h"
#include "wiring_LL.h"

// Настройки аппаратного таймера программной ШИМ
static Timer16_HandleTypeDef pwmTimer = {};

// Адреса портов и битовые маски выводов светодиодов
static GPIO_TypeDef* ledPorts[LED_COUNT] = {};
static uint32_t ledMasks[LED_COUNT] = {};

// Новые уровни яркости, полученные от TaskActuator
static volatile uint8_t pendingLevels[LED_COUNT] = {};

// Кадр, используемый в текущем периоде ШИМ
static LedFrame activeFrame;

// Текущая фаза ШИМ
static uint8_t pwmPhase = 0;

// Настраивает светодиоды, кнопки и таймер ШИМ
void InitHardware() {
  for (uint8_t i = 0; i < LED_COUNT; ++i) {
    ledPorts[i] = digitalPinToPort(LED_PINS[i]);
    ledMasks[i] = digitalPinToBitMask(LED_PINS[i]);
    GPIO_CLEAR_PIN(ledPorts[i], ledMasks[i]);
    pinMode(LED_PINS[i], OUTPUT);
  }

  pinMode(BUTTON_MODE_PIN, INPUT);
  pinMode(BUTTON_SPEED_PIN, INPUT);

  pwmPhase = 0;

  for (uint8_t i = 0; i < LED_COUNT; ++i) {
    pendingLevels[i] = 0;
    activeFrame.levels[i] = 0;
  }

  WriteLedMask(0);

  // TIMER16_2 для периодических прерываний
  pwmTimer.Instance = TIMER16_2;
  pwmTimer.Clock.Source = TIMER16_SOURCE_INTERNAL_SYSTEM;
  pwmTimer.Clock.Prescaler = 0;
  pwmTimer.CountMode = TIMER16_COUNTMODE_INTERNAL;
  pwmTimer.ActiveEdge = TIMER16_ACTIVEEDGE_RISING;
  pwmTimer.Preload = TIMER16_PRELOAD_AFTERWRITE;
  pwmTimer.Trigger.ActiveEdge = TIMER16_TRIGGER_ACTIVEEDGE_SOFTWARE;
  pwmTimer.Trigger.TimeOut = TIMER16_TIMEOUT_DISABLE;
  pwmTimer.Filter.ExternalClock = TIMER16_FILTER_NONE;
  pwmTimer.Filter.Trigger = TIMER16_FILTER_NONE;
  pwmTimer.Waveform.Enable = TIMER16_WAVEFORM_GENERATION_DISABLE;
  pwmTimer.Waveform.Polarity = TIMER16_WAVEFORM_POLARITY_NONINVERTED;
  pwmTimer.EncoderMode = TIMER16_ENCODER_DISABLE;

  HAL_EPIC_MaskLevelClear(HAL_EPIC_TIMER16_2_MASK);
  HAL_Timer16_Init(&pwmTimer);
  TIM16_CLEAR_INT_MASK(pwmTimer, 0xFFFFFFFF);
}

// Запускает таймер и разрешает его прерывания для формирования ШИМ
// Вызывается один раз из TaskActuator после запуска планировщика
void StartHardwarePwm() {
  taskENTER_CRITICAL();

  constexpr uint32_t period = F_CPU / (LED_PWM_HZ * PWM_PHASE_COUNT);

  static_assert(period > 0 && period <= 65535, "PWM timer period out of range");

  TIM16_CLEAR_INT_MASK(pwmTimer, 0xFFFFFFFF);
  HAL_Timer16_Counter_Start_IT(&pwmTimer, period);
  HAL_EPIC_MaskLevelSet(HAL_EPIC_TIMER16_2_MASK);

  taskEXIT_CRITICAL();
}

// Возвращает текущее состояние кнопки переключения режима без подавления дребезга
bool ReadButton1() {
  return digitalRead(BUTTON_MODE_PIN) == HIGH;
}

// Возвращает текущее состояние кнопки переключения скорости без подавления дребезга
bool ReadButton2() {
  return digitalRead(BUTTON_SPEED_PIN) == HIGH;
}

// Передает новые уровни яркости обработчику ШИМ
// Ограничивает значения и защищает копирование от прерывания
void ApplyLedFrame(const LedFrame& frame) {
  taskENTER_CRITICAL();

  for (uint8_t i = 0; i < LED_COUNT; ++i) {
    pendingLevels[i] = frame.levels[i] <= MAX_LED_LEVEL
      ? frame.levels[i]
      : MAX_LED_LEVEL;
  }

  taskEXIT_CRITICAL();
}

// Включает и выключает светодиоды по битам маски
void __attribute__((section(".ram_text"))) WriteLedMask(uint8_t mask) {
  for (uint8_t i = 0; i < LED_COUNT; ++i) {
    if (mask & (1U << i))
      GPIO_SET_PIN(ledPorts[i], ledMasks[i]);
    else
      GPIO_CLEAR_PIN(ledPorts[i], ledMasks[i]);
  }
}

// Выполняет один шаг программной ШИМ
// При активной ошибке выводит ее световой код вместо обычного кадра
void __attribute__((section(".ram_text"))) PwmTimerHandler() {
  // Принимаем новый кадр только в начале периода ШИМ
  if (pwmPhase == 0) {
    for (uint8_t i = 0; i < LED_COUNT; ++i) {
      activeFrame.levels[i] = pendingLevels[i];
    }
  }

  const uint8_t mask = CalculatePwmMask(activeFrame, pwmPhase);

  // Выводим код ошибки независимо от выполнения TaskActuator
  const uint8_t fault = ReadFaultCodeFromISR();
  WriteLedMask(fault != 0 ? fault : mask);

  ++pwmPhase;

  if (pwmPhase >= PWM_PHASE_COUNT) {
    pwmPhase = 0;
  }
}

// Обслуживает передачу UART и события таймера ШИМ
extern "C" bool __attribute__((section(".ram_text"))) ISR(void) {
  ServiceUartTxInterrupt();

  if (EPIC_CHECK_TIMER16_2()) {
    const bool elapsed = TIM16_GET_ARRM_INT_STATUS(pwmTimer);

    TIM16_CLEAR_INT_MASK(pwmTimer, 0xFFFFFFFF);

    if (elapsed)
      PwmTimerHandler();
  }

  // Продолжаем стандартную обработку, включая прием UART
  return false;
}