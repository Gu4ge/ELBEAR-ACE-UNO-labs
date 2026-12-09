#pragma once

#include <stdint.h>
#include "Config.h"

// Режимы световой анимации
enum class PatternMode : uint8_t {
  Wave = 0,           // Плавная волна яркости
  Groups = 1,         // Поочередное включение групп 4+4
  SlidingWindow = 2,  // Движущееся окно
  Collision = 3       // Встречное движение двух групп
};

// Типы команд управления
enum class CommandType : uint8_t {
  SetMode,        // Установить режим по номеру
  NextMode,       // Переключить на следующий режим

  SetSpeed,       // Установить период анимации
  NextSpeed,      // Выбрать следующий предустановленный период

  SetBrightness,  // Установить ограничение яркости

  GetStatus,      // Запросить состояние и измерения
  Fault,          // Включить имитацию отказа задачи
  Clear           // Запросить восстановление после имитируемого отказа
};

// Источник команды
enum class CommandSource : uint8_t {
  Internal,  // Внутренняя команда программы
  UART,      // Команда из последовательного порта
  Button     // Команда от кнопки
};

// Команда, передаваемая через общую очередь
struct Command {
  CommandType type;
  int32_t value;
  CommandSource source;

  // Создает команду с указанными типом, значением и источником
  Command(CommandType type = CommandType::SetMode, int32_t value = 0, CommandSource source = CommandSource::Internal)
    : type(type),
      value(value),
      source(source) {
  }
};

// Состояние контроллера и начальные настройки
struct ControllerState {
  // Режим по умолчанию — плавная волна
  PatternMode mode = PatternMode::Wave;

  // Период анимации в миллисекундах
  uint32_t periodMs = 3000;

  // Ограничение яркости в процентах и ширина окна в светодиодах
  uint8_t brightness = 100;
  uint8_t windowWidth = 3;

  // Признак обратного направления
  bool reverse = false;

  // Признак аварии и ее код, нулевой код означает отсутствие ошибки
  bool fault = false;
  uint8_t faultCode = 0;

  // Время включения каждой группы в миллисекундах
  uint32_t group1PeriodMs = 1500;
  uint32_t group2PeriodMs = 1500;
};

// Ответ на UART-команду с результатом обработки и снимком состояния
struct CommandResponse {
  CommandType type;
  int32_t value;
  bool success;

  ControllerState state;
};

// Кадр из уровней яркости восьми светодиодов
// Начальные значения равны нулю, все светодиоды выключены
struct LedFrame {
  uint8_t levels[LED_COUNT] = {};
};