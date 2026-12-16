#include <Arduino.h>
#include "Node.h"

#include "RTOS.h"
#include "Config.h"
#include "Diagnostics.h"
#include "Hardware.h"


void setup() {

  // Последовательный порт для команд и телеметрии
  Serial.begin(UART_BAUD_RATE);

  InitHardware();
  InitNode();

  // Три очереди обмена данными
  // commandQueue - команды от кнопок и UART
  // ledQueue - последний рассчитанный кадр светодиодов
  // responseQueue - результат обработки UART-команды
  if (!InitQueues()) {

    while (true) {
    }
  }

  // мьютекс для защиты общего состояния
  // контроллера при обращении к нему из разных задач
  if (!InitMutexes()) {

    while (true) {
    }
  }

  // Начальное время подтверждения активности всех задач
  // и точку отсчета начального интервала диагностики
  
  InitHeartbeat();

  // Создаются задачи и выделяются их стеки
  if (!InitTasks()) {
    Serial.println("ERROR: Task creation failed");

    while (true) {
    }
  }

  // Создаем программный таймер телеметрии и передаем FreeRTOS запрос на его запуск
  if (!InitTimers()) {

    
    while (true) {
    }
  }

  noInterrupts();
}


void loop() {
}