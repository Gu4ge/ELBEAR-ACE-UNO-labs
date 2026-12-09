#pragma once

#include <stdint.h>

// Количество светодиодов
constexpr uint8_t LED_COUNT = 8;

// Максимальный уровень яркости, значения от 0 до 31
constexpr uint8_t MAX_LED_LEVEL = 31;

// Вместимость очереди команд от кнопок и UART
constexpr uint8_t COMMAND_QUEUE_LENGTH = 8;

// Вместимость очереди ответов на UART-команды
constexpr uint8_t RESPONSE_QUEUE_LENGTH = 1;

// Допустимые границы периода анимации для команды SPEED в мс
constexpr uint32_t MIN_PERIOD_MS = 1400;
constexpr uint32_t MAX_PERIOD_MS = 10000;

// Периоды для переключения кнопкой скорости
// Через UART можно задать произвольный период в допустимом диапазоне
constexpr uint32_t BUTTON_SPEED_PERIODS_MS[] = {6000, 3000, 1500};

// Допустимые границы времени включения каждой группы светодиодов
constexpr uint32_t MIN_GROUP_PERIOD_MS = 100;
constexpr uint32_t MAX_GROUP_PERIOD_MS = 5000;

// Скорость обмена по UART
constexpr uint32_t UART_BAUD_RATE = 9600;

// Размер буфера строки команды + '/0'
constexpr uint8_t UART_BUFFER_SIZE = 32;

// Максимальное количество принимаемых байтов за один проход обработки UART
constexpr uint8_t UART_RX_LIMIT = 32;