#pragma once

#include <Arduino_FreeRTOS.h>
#include <stdint.h>

// Период опроса кнопок 10 мс, преобразованный в тики FreeRTOS
constexpr TickType_t INPUT_PERIOD = pdMS_TO_TICKS(10);

// Период обработки команд и расчета анимации 20 мс
constexpr TickType_t PATTERN_PERIOD = pdMS_TO_TICKS(20);

// Период обновления кадра драйвера светодиодов 10 мс
constexpr TickType_t ACTUATOR_PERIOD = pdMS_TO_TICKS(10);

// Период проверки активности задач и памяти 100 мс
constexpr TickType_t DIAGNOSTICS_PERIOD = pdMS_TO_TICKS(100);

// Период обработки UART-команд и вывода 10 мс
constexpr TickType_t TELEMETRY_PERIOD = pdMS_TO_TICKS(10);

// Размер стека каждой задачи в элементах, на этой платформе 128 элементов = 512 байт
constexpr uint16_t STACK_SIZE = 128;

// Приоритеты задач, большее значение означает более высокий приоритет
constexpr UBaseType_t INPUT_PRIORITY = 2;

constexpr UBaseType_t PATTERN_PRIORITY = 2;

constexpr UBaseType_t ACTUATOR_PRIORITY = 3;

constexpr UBaseType_t DIAGNOSTICS_PRIORITY = 3;

constexpr UBaseType_t TELEMETRY_PRIORITY = 1;

// Период уведомления TaskTelemetry о выводе телеметрии 500 мс
constexpr TickType_t TELEMETRY_TIMER_PERIOD = pdMS_TO_TICKS(500);

// Допустимое время без heartbeat и длительность окна наблюдения 200 мс
constexpr TickType_t HEARTBEAT_TIMEOUT = pdMS_TO_TICKS(200);

// Начальный интервал 500 мс перед включением контроля активности задач
constexpr TickType_t HEARTBEAT_STARTUP_GRACE = pdMS_TO_TICKS(500);

// Максимальное ожидание получения мьютекса общего состояния 10 мс
constexpr TickType_t STATE_MUTEX_TIMEOUT = pdMS_TO_TICKS(10);

// Время ожидания ответа на UART-команду до сообщения о таймауте 200 мс
constexpr TickType_t COMMAND_RESPONSE_TIMEOUT = pdMS_TO_TICKS(200);

// Время устойчивого состояния кнопки для подавления дребезга в миллисекундах
constexpr uint32_t BUTTON_DEBOUNCE_MS = 30;