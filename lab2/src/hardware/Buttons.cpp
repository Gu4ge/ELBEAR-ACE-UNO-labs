#include "Buttons.h"
#include "RTOS.h"
#include "Diagnostics.h"

// Задает время подавления дребезга кнопки
DebouncedButton::DebouncedButton(uint32_t debounceMs) : debounceMs_(debounceMs) {}

// Обновляет состояние кнопки с подавлением дребезга
// Возвращает true только при новом подтвержденном нажатии
bool DebouncedButton::Update(bool rawPressed, uint32_t nowMs) {
  // Запоминаем изменение входного сигнала и его время
  if (rawPressed != rawPressed_) {
    rawPressed_ = rawPressed;
    lastChangeMs_ = nowMs;
  }

  // Принимаем новое состояние после окончания интервала дребезга
  if (rawPressed_ != stablePressed_) {
    const uint32_t elapsed = nowMs - lastChangeMs_;

    if (elapsed >= debounceMs_) {
      stablePressed_ = rawPressed_;

      return stablePressed_;
    }
  }

  return false;
}

// Возвращает подтвержденное состояние кнопки
bool DebouncedButton::IsPressed() const {
  return stablePressed_;
}

// Количество команд кнопок, потерянных из-за заполнения очереди
static uint32_t droppedButtonCommands = 0;

// Возвращает счетчик потерянных команд с защитой чтения
uint32_t GetDroppedButtonCommands() {
  taskENTER_CRITICAL();
  const uint32_t count = droppedButtonCommands;
  taskEXIT_CRITICAL();
  return count;
}

// Отправляет команду кнопки в общую очередь без ожидания
// При аварии игнорирует команду, при заполнении очереди учитывает потерю
void QueueButtonCommand(CommandType type) {
  if (IsFaultActive())
    return;

  const Command cmd(type, type == CommandType::AutoManual ? 2 : 0, CommandSource::Button);

  if (xQueueSend(commandQueue, &cmd, 0) != pdPASS) {
    taskENTER_CRITICAL();
    ++droppedButtonCommands;
    taskEXIT_CRITICAL();
  }
}