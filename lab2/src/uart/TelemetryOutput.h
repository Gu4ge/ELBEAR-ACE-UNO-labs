#pragma once

#include "Types.h"

// Помещает текст в буфер UART и разрешает прерывание передачи
bool QueueText(const char* text);

// Помещает сообщение о первой аварии до сброса платы
bool QueueFaultChange(uint8_t faultCode);

// Формирует краткую периодическую телеметрию состояния контроллера
void QueuePeriodicState();

// Разделы STATUS передаются по одному, чтобы не переполнять буфер UART
enum class StatusSection : uint8_t {
  State,              // Параметры контроллера и состояние ошибки
  Diagnostics,        // Активность задач и счетчики диагностики
  Memory,             // Свободная куча и минимальные остатки стеков
  Sensors,
  TimingInput,        // Временные характеристики TaskInput
  TimingPattern,      // Временные характеристики TaskPattern
  TimingActuator,     // Временные характеристики TaskActuator
  TimingDiagnostics,  // Временные характеристики TaskDiagnostics
  TimingTelemetry,    // Временные характеристики TaskTelemetry
  Uart,               // Потери сообщений и ошибки форматирования
  Done                // Завершающий ответ OK
};

// Помещает очередной раздел STATUS в буфер передачи
// Возвращает true после помещения всего ответа вместе с OK
// Возвращает false, если требуется следующий вызов или ожидание свободного места
bool ProcessStatusOutput(StatusSection& section, ControllerState& state);