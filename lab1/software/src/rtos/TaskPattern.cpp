#include <Arduino.h>
#include "RTOS.h"
#include "RTOSConfig.h"
#include "Controller.h"
#include "Patterns.h"
#include "Diagnostics.h"
#include "Timing.h"

// Обрабатывает команды и рассчитывает кадры анимации каждые 20 мс
// Только эта задача изменяет controllerState и фазу анимации
void TaskPattern(void* pvParameters) {
  (void)pvParameters;

  TickType_t lastWakeTime = xTaskGetTickCount();

  TaskTiming timing(TaskId::Pattern, PATTERN_PERIOD * portTICK_PERIOD_MS * 1000UL);

  // Текущее время внутри цикла анимации
  uint32_t elapsedMs = 0;

  LedFrame frame;
  Command cmd;

  ControllerState snapshot;

  for (;;) {
    timing.Begin(lastWakeTime);

    // Получаем доступ к общему состоянию с ограниченным ожиданием
    if (xSemaphoreTake(stateMutex, STATE_MUTEX_TIMEOUT) == pdTRUE) {
      SyncFaultState(controllerState);

      // Обрабатываем не более восьми команд за одну итерацию
      for (uint8_t i = 0; i < COMMAND_QUEUE_LENGTH; ++i) {
        if (xQueueReceive(commandQueue, &cmd, 0) != pdPASS) {
          break;
        }

        SyncFaultState(controllerState);

        ControllerState oldState = controllerState;

        bool success = false;

        switch (cmd.type) {
          // Включаем имитацию отказа указанной задачи
          case CommandType::Fault:
            {
              success = InjectFault(cmd.value);

              break;
            }

          // Запрашиваем восстановление после имитируемого отказа
          case CommandType::Clear:
            {
              success = RequestClearFault();

              break;
            }

          default:
            {
              // Проверяем команду на копии состояния
              ControllerState candidate = controllerState;
              success = ProcessCommand(candidate, cmd);

              // Повторно проверяем аварию и применяем изменения без прерываний
              taskENTER_CRITICAL();
              SyncFaultState(candidate);

              if (candidate.fault && cmd.type != CommandType::GetStatus) {
                success = false;
              }

              if (success) {
                controllerState = candidate;
              }
              taskEXIT_CRITICAL();

              break;
            }
        }

        // После успешной команды согласуем фазу с новыми параметрами
        if (success) {
          UpdateAnimationPhase(oldState, controllerState, elapsedMs);
        }

        SyncFaultState(controllerState);

        // Передаем результат UART-команды в TaskTelemetry
        if (cmd.source == CommandSource::UART) {
          CommandResponse response = { cmd.type, cmd.value, success, controllerState };

          xQueueSend(responseQueue, &response, 0);
        }
      }

      // Сохраняем снимок состояния и освобождаем мьютекс перед расчетом кадра
      SyncFaultState(controllerState);

      snapshot = controllerState;

      xSemaphoreGive(stateMutex);

      // При аварии обычная анимация не рассчитывается
      if (!snapshot.fault) {
        switch (snapshot.mode) {
          case PatternMode::Wave:
            CalculateWave(frame, snapshot, elapsedMs);
            break;

          case PatternMode::Groups:
            CalculateGroups(frame, snapshot, elapsedMs);
            break;

          case PatternMode::SlidingWindow:
            CalculateSlidingWindow(frame, snapshot, elapsedMs);
            break;

          case PatternMode::Collision:
            CalculateCollision(frame, snapshot, elapsedMs);
            break;

          default:
            frame = LedFrame{};
            break;
        }

        // Заменяем предыдущий кадр в очереди самым новым
        xQueueOverwrite(ledQueue, &frame);

        // Продвигаем время анимации на один период задачи
        elapsedMs = (elapsedMs + PATTERN_PERIOD * portTICK_PERIOD_MS) % GetAnimationPeriod(snapshot);
      }

      // Подтверждаем активность после успешного получения мьютекса
      UpdateHeartbeat(TaskId::Pattern);
    }

    timing.End();

    // Ожидаем следующего планового запуска задачи
    xTaskDelayUntil(&lastWakeTime, PATTERN_PERIOD);
  }
}