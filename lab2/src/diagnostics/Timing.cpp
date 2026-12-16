#include <Arduino.h>
#include "Diagnostics.h"
#include <Arduino_FreeRTOS.h>

#include "Timing.h"

// Количество задач, для которых собираются измерения
static constexpr uint8_t TASK_COUNT = static_cast<uint8_t>(TaskId::Count);

// Накопленные временные характеристики каждой задачи
static TimingInfo timingData[TASK_COUNT];

// Сохраняет измерения очередной итерации задачи
// Обновляет счетчики, суммарное время и минимальные и максимальные значения
void RecordTiming(TaskId id, uint32_t executionUs, uint32_t jitterUs, bool deadlineMissed, TickType_t releaseDelayTicks) {
  const uint8_t index = static_cast<uint8_t>(id);

  if (index >= TASK_COUNT)
    return;

  taskENTER_CRITICAL();

  TimingInfo& info = timingData[index];

  ++info.iterations;

  // Длительность итерации в микросекундах
  info.lastExecutionUs = executionUs;

  info.totalExecutionUs += executionUs;

  if (executionUs < info.minExecutionUs) {
    info.minExecutionUs = executionUs;
  }

  if (executionUs > info.maxExecutionUs) {
    info.maxExecutionUs = executionUs;
  }

  // Положительное отклонение запуска от относительного расписания
  info.lastJitterUs = jitterUs;

  if (jitterUs > info.maxJitterUs) {
    info.maxJitterUs = jitterUs;
  }

  // Запаздывание запуска относительно планового тика
  info.lastReleaseDelayTicks = releaseDelayTicks;

  if (releaseDelayTicks > info.maxReleaseDelayTicks) {
    info.maxReleaseDelayTicks = releaseDelayTicks;
  }

  // Количество завершений итерации с пропуском установленного срока
  if (deadlineMissed) {
    ++info.deadlineMisses;
  }

  taskEXIT_CRITICAL();
}

// Копирует временные характеристики указанной задачи
// Возвращает true, если зарегистрирована хотя бы одна итерация
bool ReadTimingInfo(TaskId id, TimingInfo& info) {
  const uint8_t index = static_cast<uint8_t>(id);

  if (index >= TASK_COUNT)
    return false;

  taskENTER_CRITICAL();

  info = timingData[index];

  taskEXIT_CRITICAL();

  return info.iterations > 0;
}

// Возвращает среднюю длительность итерации в микросекундах
uint32_t GetAverageExecutionTime(const TimingInfo& info) {
  if (info.iterations == 0)
    return 0;

  return static_cast<uint32_t>(info.totalExecutionUs / info.iterations);
}

// Сохраняет идентификатор задачи и переводит ее период из микросекунд в тики
// Минимальный период для контроля сроков составляет один тик
TaskTiming::TaskTiming(TaskId id, uint32_t periodUs)
  : id_(id), periodTicks_(pdMS_TO_TICKS(periodUs / 1000UL)) {
  if (periodTicks_ == 0) {
    periodTicks_ = 1;
  }
}

// Отмечает начало итерации и рассчитывает запаздывание запуска
void TaskTiming::Begin(TickType_t plannedTick) {
  plannedTick_ = plannedTick;
  const TickType_t currentTick = xTaskGetTickCount();
  startUs_ = micros();

  releaseDelayTicks_ = currentTick - plannedTick_;

  // Задаем точку отсчета при первом запуске и обновляем ее каждые 10 минут
  // Это ограничивает накопление расхождения между отсчетами времени
  if (!initialized_ || static_cast<TickType_t>(plannedTick_ - referenceTick_) >= pdMS_TO_TICKS(600000UL)) {
    referenceTick_ = plannedTick_;
    referenceUs_ = startUs_;
    initialized_ = true;
  }

  // Учитываем только положительное отклонение от относительного расписания
  const uint32_t tickUs = portTICK_PERIOD_MS * 1000UL;
  const uint32_t expectedUs = referenceUs_ + static_cast<uint32_t>(plannedTick_ - referenceTick_) * tickUs;
  const int32_t deviation = static_cast<int32_t>(startUs_ - expectedUs);
  jitterUs_ = deviation > 0 ? static_cast<uint32_t>(deviation) : 0;
}

// Измеряет длительность итерации и сохраняет результаты
// Завершение в тик следующего планового запуска или позже считается пропуском срока
void TaskTiming::End() {
  const uint32_t endUs = micros();
  const TickType_t endTick = xTaskGetTickCount();
  const uint32_t executionUs = endUs - startUs_;

  const bool deadlineMissed = static_cast<TickType_t>(endTick - plannedTick_) >= periodTicks_;

  if (deadlineMissed) Alarm(8);
  RecordTiming(id_, executionUs, jitterUs_, deadlineMissed, releaseDelayTicks_);
}
