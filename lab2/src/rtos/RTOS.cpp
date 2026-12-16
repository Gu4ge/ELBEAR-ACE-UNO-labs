#include <Arduino.h>

#include "RTOSConfig.h"
#include "RTOS.h"
#include "Config.h"
#include "Types.h"

// Дескрипторы пяти задач FreeRTOS
TaskHandle_t inputHandle = nullptr;
TaskHandle_t patternHandle = nullptr;
TaskHandle_t actuatorHandle = nullptr;
TaskHandle_t diagnosticsHandle = nullptr;
TaskHandle_t telemetryHandle = nullptr;

// Дескрипторы очередей кадров, команд и ответов
QueueHandle_t ledQueue = nullptr;
QueueHandle_t commandQueue = nullptr;
QueueHandle_t responseQueue = nullptr;

// Мьютекс для защиты общего состояния контроллера
SemaphoreHandle_t stateMutex = nullptr;

// Дескриптор программного таймера телеметрии
TimerHandle_t telemetryTimer = nullptr;

// При срабатывании таймера уведомляет TaskTelemetry о необходимости вывода
static void TelemetryTimerCallback(TimerHandle_t timer) {
  (void)timer;

  if (telemetryHandle != nullptr) {
    xTaskNotifyGive(telemetryHandle);
  }
}

// Создает очереди команд, кадров светодиодов и ответов
// Возвращает false, если хотя бы одну очередь создать не удалось
bool InitQueues() {
  commandQueue = xQueueCreate(COMMAND_QUEUE_LENGTH, sizeof(Command));

  if (commandQueue == nullptr) {
    Serial.println("ERROR: CommandQueue creation failed");

    return false;
  }

  ledQueue = xQueueCreate(1, sizeof(LedFrame));

  if (ledQueue == nullptr) {
    Serial.println("ERROR: LedQueue creation failed");

    return false;
  }

  responseQueue = xQueueCreate(RESPONSE_QUEUE_LENGTH, sizeof(CommandResponse));

  if (responseQueue == nullptr) {
    Serial.println("ERROR: ResponseQueue creation failed");

    return false;
  }

  return true;
}

// Создает мьютекс для защиты общего состояния контроллера
// Возвращает true при успешном создании
bool InitMutexes() {
  stateMutex = xSemaphoreCreateMutex();

  if (stateMutex == nullptr) {
    Serial.println("ERROR: StateMutex creation failed");

    return false;
  }

  return true;
}

// Создает пять задач с заданными размерами стеков и приоритетами
// Сохраняет их дескрипторы и возвращает true, если созданы все задачи
bool InitTasks() {
  bool success = true;

  success &= (xTaskCreate(TaskInput, "Input", STACK_SIZE, nullptr, INPUT_PRIORITY, &inputHandle) == pdPASS);

  success &= (xTaskCreate(TaskPattern, "Pattern", STACK_SIZE, nullptr, PATTERN_PRIORITY, &patternHandle) == pdPASS);

  success &= (xTaskCreate(TaskActuator, "Actuator", STACK_SIZE + 16, nullptr, ACTUATOR_PRIORITY, &actuatorHandle) == pdPASS);

  success &= (xTaskCreate(TaskDiagnostics, "Diagnostics", STACK_SIZE, nullptr, DIAGNOSTICS_PRIORITY, &diagnosticsHandle) == pdPASS);

  success &= (xTaskCreate(TaskTelemetry, "Telemetry", STACK_SIZE + 32, nullptr, TELEMETRY_PRIORITY, &telemetryHandle) == pdPASS);

  return success;
}

// Создает периодический таймер телеметрии и передает запрос на его запуск
// Возвращает false при ошибке создания таймера или отправки запроса
bool InitTimers() {
  telemetryTimer = xTimerCreate("TelemetryTimer", TELEMETRY_TIMER_PERIOD, pdTRUE, nullptr, TelemetryTimerCallback);

  if (telemetryTimer == nullptr) {
    Serial.println("ERROR: Telemetry timer creation failed");

    return false;
  }

  if (xTimerStart(telemetryTimer, 0) != pdPASS) {
    Serial.println("ERROR: Telemetry timer start failed");

    return false;
  }

  return true;
}