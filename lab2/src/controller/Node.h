#pragma once

// Датчик движения HC-SR505 подключен к D6
constexpr bool USE_PIR = true;
#include "Types.h"

enum class Mode : uint8_t { Init, Normal, Attention, Danger, Manual, Safe };

struct NodeData {
  Mode mode = Mode::Init;
  uint32_t rangeMs = 0, pirMs = 0, rangeErrors = 0, angleErrors = 0;
  uint32_t eventMs = 0, dangers = 0;
  uint16_t raw = 0, mm = 0, target = 10, angle = 10;
  bool rangeOK = false, pirOK = false, motion = false, eco = false;
};

// Настраивает датчики и частоту ШИМ сервопривода
void InitNode();
// Обновляет измерения, состояние автомата и задание угла
void ControlStep();
// Плавно изменяет управляющий импульс SG90
void ServoStep();
// Выполняет команды управления приводом и датчиками
bool NodeCommand(const Command& cmd);
// Возвращает согласованный снимок данных для UART
NodeData ReadNode();
const char* ModeName(Mode mode);
void Indicate(LedFrame& frame, uint8_t brightness);

