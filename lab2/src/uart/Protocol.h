#pragma once

#include "Types.h"

// Разбирает текст команды и записывает ее тип и аргумент в cmd
// Возвращает true при успешном разборе и false при неверном формате
bool ParseCommand(const char* text, Command& cmd);