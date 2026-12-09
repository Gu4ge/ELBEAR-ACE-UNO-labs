#pragma once

#include <stdint.h>
#include "Types.h"

// Обработка кнопки с подавлением дребезга
class DebouncedButton
{
public:
    // Задает время подавления дребезга, по умолчанию 30 мс
    explicit DebouncedButton(uint32_t debounceMs = 30);

    // Обновляет состояние и возвращает true при новом подтвержденном нажатии
    bool Update(bool rawPressed, uint32_t nowMs);

    // Возвращает подтвержденное состояние кнопки
    bool IsPressed() const;

private:
    // Время подавления дребезга в мс
    uint32_t debounceMs_;

    // Время последнего изменения входного сигнала
    uint32_t lastChangeMs_ = 0;

    // Последнее считанное состояние входа
    bool rawPressed_ = false;

    // Подтвержденное состояние после подавления дребезга
    bool stablePressed_ = false;
};

// Отправляет команду кнопки в общую очередь
void QueueButtonCommand(CommandType type);

// Возвращает количество команд кнопок, потерянных из-за заполнения очереди
uint32_t GetDroppedButtonCommands();