#pragma once

#include <stdint.h>

#include "Types.h"

// Настраивает светодиоды, кнопки и таймер ШИМ без запуска его прерываний
void InitHardware();

// Запускает таймер ШИМ один раз из TaskActuator после старта планировщика
void StartHardwarePwm();

// Возвращает состояние кнопки переключения режима без подавления дребезга
bool ReadButton1();

// Возвращает состояние кнопки переключения скорости без подавления дребезга
bool ReadButton2();

// Передает новые уровни яркости обработчику ШИМ
void ApplyLedFrame(const LedFrame& frame);

// Включает и выключает светодиоды по битам маски
void WriteLedMask(uint8_t mask);

// Выполняет один шаг программной ШИМ или выводит код активной ошибки
void PwmTimerHandler();