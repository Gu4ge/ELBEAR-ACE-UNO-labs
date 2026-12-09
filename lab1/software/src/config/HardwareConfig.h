#pragma once

#include <stdint.h>
#include "Config.h"

// Номера выводов D2–D9 на плате для подключения светодиодов
// Используются обозначения платы, а не номера GPIO микроконтроллера
constexpr uint8_t LED_PINS[LED_COUNT] = {2, 3, 4, 5, 6, 7, 8, 9};

// Вывод D10 для кнопки переключения режима
constexpr uint8_t BUTTON_MODE_PIN = 10;

// Вывод D11 для кнопки переключения скорости
constexpr uint8_t BUTTON_SPEED_PIN = 11;

// Частота полного периода программной ШИМ в герцах
constexpr uint32_t LED_PWM_HZ = 200;
