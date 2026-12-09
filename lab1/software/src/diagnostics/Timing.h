#pragma once

#include <stdint.h>

#include "Diagnostics.h"

// Накопленные временные характеристики задачи
struct TimingInfo {
  // Количество измеренных итераций
  uint32_t iterations = 0;

  // Последняя, минимальная и максимальная длительности в микросекундах
  uint32_t lastExecutionUs = 0;
  uint32_t minExecutionUs = UINT32_MAX;
  uint32_t maxExecutionUs = 0;

  // Суммарная длительность для вычисления среднего значения
  uint64_t totalExecutionUs = 0;

  // Последнее и максимальное положительное отклонение запуска
  // от относительного расписания в микросекундах
  uint32_t lastJitterUs = 0;
  uint32_t maxJitterUs = 0;

  // Количество итераций, завершенных в срок следующего запуска или позже
  uint32_t deadlineMisses = 0;

  // Последнее и максимальное запаздывание запуска в тиках
  TickType_t lastReleaseDelayTicks = 0;
  TickType_t maxReleaseDelayTicks = 0;
};

// Сохраняет измерения очередной итерации указанной задачи
void RecordTiming(TaskId id, uint32_t executionUs, uint32_t jitterUs, bool deadlineMissed, TickType_t releaseDelayTicks);

// Копирует измерения задачи и возвращает признак наличия данных
bool ReadTimingInfo(TaskId id, TimingInfo& info);

// Возвращает среднюю длительность итерации в микросекундах
uint32_t GetAverageExecutionTime(const TimingInfo& info);

// Измеряет длительность итераций, запаздывание запуска и пропуски сроков
class TaskTiming {
public:
  // Сохраняет идентификатор задачи и ее период в микросекундах
  TaskTiming(TaskId id, uint32_t periodUs);

  // Отмечает начало итерации относительно планового тика запуска
  void Begin(TickType_t plannedTick);

  // Завершает измерение и сохраняет результаты
  void End();

private:
  // Идентификатор измеряемой задачи
  TaskId id_;

  // Период задачи в тиках
  TickType_t periodTicks_;

  // Плановый тик запуска и фактическое запаздывание
  TickType_t plannedTick_ = 0;
  TickType_t releaseDelayTicks_ = 0;

  // Время начала текущей итерации в микросекундах
  uint32_t startUs_ = 0;

  // Точка отсчета относительного расписания в микросекундах и тиках
  uint32_t referenceUs_ = 0;
  TickType_t referenceTick_ = 0;

  // Положительное отклонение текущего запуска в микросекундах
  uint32_t jitterUs_ = 0;

  // Признак установки точки отсчета
  bool initialized_ = false;
};