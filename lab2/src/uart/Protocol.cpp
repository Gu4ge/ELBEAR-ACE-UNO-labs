#include "Protocol.h"

#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <ctype.h>

// Описание команды: название, внутренний тип и необходимость аргумента
struct CommandDescriptor {
  const char* name;
  CommandType type;
  bool requiresValue;
};

// Список поддерживаемых текстовых команд
static const CommandDescriptor commands[] = {
  { "SETMODE", CommandType::AutoManual, true },
  { "SETANGEL", CommandType::Angle, true },
  { "SETANGLE", CommandType::Angle, true },
  { "CALIBRATE", CommandType::Calibrate, true },
  { "FAULTSENSOR", CommandType::SensorFault, true },
  { "MODE", CommandType::SetMode, true },
  { "SPEED", CommandType::SetSpeed, true },
  { "BRIGHT", CommandType::SetBrightness, true },

  { "STATUS", CommandType::GetStatus, false },
  { "FAULT", CommandType::Fault, true },
  { "CLEAR", CommandType::Clear, false }
};

// Разбирает текст команды и записывает ее тип и аргумент в cmd
// Возвращает false при неизвестной команде или неверном формате
// Допустимый диапазон конкретного параметра проверяется при выполнении команды
bool ParseCommand(const char* text, Command& cmd) {
  if (text == nullptr)
    return false;

  // Пропускаем пробельные символы в начале строки
  while (isspace(static_cast<unsigned char>(*text)))
    ++text;

  for (const auto& descriptor : commands) {
    const size_t length = strlen(descriptor.name);

    // Ищем название команды с учетом регистра
    if (strncmp(text, descriptor.name, length) != 0)
      continue;

    const char* argument = text + length;

    // После названия допускается только пробельный символ или конец строки
    if (*argument != '\0' && !isspace(static_cast<unsigned char>(*argument))) {
      continue;
    }

    while (isspace(static_cast<unsigned char>(*argument)))
      ++argument;

    int32_t value = 0;

    if (descriptor.type == CommandType::AutoManual ||
        descriptor.type == CommandType::Calibrate || descriptor.type == CommandType::SensorFault) {
      size_t n = strcspn(argument, " \t\r\n");
      const char* rest = argument + n;
      while (isspace(static_cast<unsigned char>(*rest))) ++rest;
      if (*rest) return false;
      auto match = [&](const char* s) { return strlen(s) == n && !strncmp(argument, s, n); };
      if (descriptor.type == CommandType::AutoManual) {
        if (match("AUTO")) value = 0;
        else if (match("MANUAL")) value = 1;
        else return false;
      } else if (match("HC-SR04") || match("SR04")) value = 6;
      else if (match("HC-SR505") || match("HC-SR501") || match("PIR")) value = 7;
      else return false;
    } else if (descriptor.requiresValue) {
      char* end = nullptr;

      errno = 0;

      // Преобразуем аргумент в целое десятичное число
      long parsedValue = strtol(argument, &end, 10);

      // Отклоняем отсутствующее число и выход за диапазон int32_t
      if (end == argument || errno == ERANGE ||
          parsedValue < INT32_MIN || parsedValue > INT32_MAX) {
        return false;
      }

      while (isspace(static_cast<unsigned char>(*end)))
        ++end;

      // После числа не должно быть дополнительных аргументов или символов
      if (*end != '\0')
        return false;

      value = static_cast<int32_t>(parsedValue);
    } else {
      // Для STATUS и CLEAR аргументы не допускаются
      if (*argument != '\0')
        return false;
    }

    cmd.type = descriptor.type;
    cmd.value = value;

    return true;
  }

  return false;
}
