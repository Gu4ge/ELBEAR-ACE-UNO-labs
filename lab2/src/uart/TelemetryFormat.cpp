#include "TelemetryFormat.h"

namespace {

// Вспомогательный класс для записи текста в буфер с контролем свободного места
class Writer {
public:
  // Сохраняет начало буфера и его вместимость
  Writer(char* output, size_t capacity)
    : next_(output), remaining_(capacity) {}

  // Добавляет один символ, оставляя место для завершающего нулевого символа
  bool Put(char ch) {
    if (remaining_ <= 1)
      return false;

    *next_++ = ch;
    --remaining_;
    *next_ = '\0';

    return true;
  }

  // Добавляет строку в буфер
  // Возвращает false при неверном указателе или нехватке места
  bool Text(const char* text) {
    if (text == nullptr)
      return false;

    while (*text) {
      if (!Put(*text++))
        return false;
    }

    return true;
  }

  // Записывает беззнаковое число в десятичной или шестнадцатеричной форме
  // При необходимости дополняет запись ведущими нулями до minDigits
  bool Number(unsigned long value, unsigned int base, unsigned int minDigits = 1) {
    char digits[sizeof(unsigned long) * 3];
    size_t count = 0;

    // Получаем цифры числа в обратном порядке
    do {
      const unsigned int digit = value % base;
      digits[count++] = digit < 10 ? '0' + digit : 'A' + digit - 10;
      value /= base;
    } while (value != 0);

    while (count < minDigits)
      digits[count++] = '0';

    // Переносим цифры в выходной буфер в правильном порядке
    while (count > 0) {
      if (!Put(digits[--count]))
        return false;
    }

    return true;
  }

private:
  // Адрес следующего свободного символа
  char* next_;

  // Оставшееся место, включая завершающий нулевой символ
  size_t remaining_;
};
}

// Формирует строку телеметрии
// Возвращает false при неверных параметрах, неподдерживаемом формате или нехватке места
bool FormatTelemetry(char* output, size_t capacity, const char* format, va_list args) {
  if (output == nullptr || capacity == 0)
    return false;

  output[0] = '\0';

  if (format == nullptr)
    return false;

  Writer writer(output, capacity);

  while (*format) {
    // Обычные символы копируем без преобразования
    if (*format != '%') {
      if (!writer.Put(*format++))
        return false;

      continue;
    }

    ++format;

    switch (*format) {
      // Вывод символа процента
      case '%':
        if (!writer.Put('%')) return false;
        ++format;
        break;

      // Вывод строки
      case 's':
        if (!writer.Text(va_arg(args, const char*))) return false;
        ++format;
        break;

      // Вывод беззнакового целого числа
      case 'u':
        if (!writer.Number(va_arg(args, unsigned int), 10)) return false;
        ++format;
        break;

      // Вывод беззнакового числа типа unsigned long
      case 'l':
        ++format;
        if (*format != 'u') return false;
        if (!writer.Number(va_arg(args, unsigned long), 10)) return false;
        ++format;
        break;

      // Вывод шестнадцатеричного числа минимум из двух цифр
      case '0':
        ++format;
        if (*format != '2') return false;
        ++format;
        if (*format != 'X') return false;
        if (!writer.Number(va_arg(args, unsigned int), 16, 2)) return false;
        ++format;
        break;

      default:
        return false;
    }
  }

  return true;
}