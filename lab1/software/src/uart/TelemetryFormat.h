#pragma once

#include <stddef.h>
#include <stdarg.h>

// Формирует строку телеметрии
// Возвращает false при неверных параметрах, неподдерживаемом формате или нехватке места
bool FormatTelemetry(char* output, size_t capacity, const char* format, va_list args);
