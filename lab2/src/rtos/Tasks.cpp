#include <Arduino.h>
#include "Node.h"
#include "RTOS.h"
#include "RTOSConfig.h"
#include "Buttons.h"
#include "Diagnostics.h"
#include "Hardware.h"
#include "Timing.h"
#include "Telemetry.h"

// Опрашивает кнопки каждые 10 мс и отправляет команды при подтвержденном нажатии
void TaskInput(void* pvParameters) {
  (void)pvParameters;

  TickType_t lastWakeTime = xTaskGetTickCount();

  TaskTiming timing(TaskId::Input, INPUT_PERIOD * portTICK_PERIOD_MS * 1000UL);

  DebouncedButton button1(BUTTON_DEBOUNCE_MS);
  DebouncedButton button2(BUTTON_DEBOUNCE_MS);

  for (;;) {
    timing.Begin(lastWakeTime);

    const uint32_t nowMs = static_cast<uint32_t>(xTaskGetTickCount()) * portTICK_PERIOD_MS;

    // Первая кнопка переключает AUTO и MANUAL
    if (button1.Update(ReadButton1(), nowMs)) {
      QueueButtonCommand(CommandType::AutoManual);
    }

    // Вторая кнопка переключает скорость анимации
    if (button2.Update(ReadButton2(), nowMs)) {
      QueueButtonCommand(CommandType::NextSpeed);
    }

    UpdateHeartbeat(TaskId::Input);

    timing.End();

    xTaskDelayUntil(&lastWakeTime, INPUT_PERIOD);
  }
}

// Обновляет привод и светодиоды каждые 10 мс и проверяет активность диагностики
void TaskActuator(void* pvParameters) {
  (void)pvParameters;

  // Запускаем аппаратный таймер ШИМ после старта планировщика
  StartHardwarePwm();

  TickType_t lastWakeTime = xTaskGetTickCount();

  TaskTiming timing(TaskId::Actuator, ACTUATOR_PERIOD * portTICK_PERIOD_MS * 1000UL);

  LedFrame frame;

  for (;;) {
    timing.Begin(lastWakeTime);

    // Проверяем активность диагностики после начального интервала
    if (IsHeartbeatMonitoringReady()) {
      if (!CheckHeartbeat(TaskId::Diagnostics)) {
        SetFault(TaskId::Diagnostics);
      }
    }

    ServoStep();
    // В Safe код ошибки выводится напрямую из прерывания ШИМ
    if (!IsFaultActive() && xQueueReceive(ledQueue, &frame, 0) == pdPASS)
      ApplyLedFrame(frame);

    UpdateHeartbeat(TaskId::Actuator);

    timing.End();

    xTaskDelayUntil(&lastWakeTime, ACTUATOR_PERIOD);
  }
}

// Каждые 100 мс проверяет активность задач и обновляет сведения о памяти
void TaskDiagnostics(void* pvParameters) {
  (void)pvParameters;

  TickType_t lastWakeTime = xTaskGetTickCount();

  TaskTiming timing(TaskId::Diagnostics, DIAGNOSTICS_PERIOD * portTICK_PERIOD_MS * 1000UL);

  for (;;) {
    timing.Begin(lastWakeTime);

    if (IsHeartbeatMonitoringReady()) {
      // Проверяем завершенное окно активности
      CheckHeartbeatWindow();

      // Дополнительно проверяем время последнего heartbeat остальных задач
      for (uint8_t i = 0; i < static_cast<uint8_t>(TaskId::Count); ++i) {
        const TaskId id = static_cast<TaskId>(i);

        if (id == TaskId::Diagnostics)
          continue;

        if (!CheckHeartbeat(id)) {
          SetFault(id);
          if (id == TaskId::Actuator) ServoStep();
        }
      }
    }

    UpdateMemoryInfo();

    UpdateHeartbeat(TaskId::Diagnostics);

    timing.End();

    xTaskDelayUntil(&lastWakeTime, DIAGNOSTICS_PERIOD);
  }
}

// Каждые 10 мс вызывает обработку UART, подтверждает активность и измеряет время
void TaskTelemetry(void* pvParameters) {
  (void)pvParameters;

  // Постоянные данные хранятся вне стека задачи
  static TickType_t lastWakeTime = xTaskGetTickCount();
  static TaskTiming timing(TaskId::Telemetry, TELEMETRY_PERIOD * portTICK_PERIOD_MS * 1000UL);

  for (;;) {
    timing.Begin(lastWakeTime);
    ProcessTelemetry();
    UpdateHeartbeat(TaskId::Telemetry);
    timing.End();
    xTaskDelayUntil(&lastWakeTime, TELEMETRY_PERIOD);
  }
}
