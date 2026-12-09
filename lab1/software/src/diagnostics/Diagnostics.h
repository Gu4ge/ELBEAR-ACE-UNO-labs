#pragma once

#include <Arduino_FreeRTOS.h>
#include <stdint.h>

#include "Types.h"

// Идентификаторы задач для контроля активности и измерений
enum class TaskId : uint8_t {
  Input = 0,
  Pattern,
  Actuator,
  Diagnostics,
  Telemetry,

  // Количество задач
  Count
};

// Сведения об использовании памяти
struct MemoryInfo {
  // Текущий свободный объем кучи FreeRTOS в байтах
  size_t freeHeap;

  // Минимальный наблюдавшийся свободный объем кучи в байтах
  size_t minFreeHeap;

  // Минимальный остаток стека каждой задачи в элементах
  UBaseType_t stackFree[static_cast<uint8_t>(TaskId::Count)];
};

// Задает начальное время heartbeat всех задач
void InitHeartbeat();

// Обновляет время heartbeat и бит активности указанной задачи
void UpdateHeartbeat(TaskId id);

// Проверяет, не превышено ли допустимое время без heartbeat задачи
bool CheckHeartbeat(TaskId id);

// Проверяет окончание начального интервала перед контролем задач
bool IsHeartbeatMonitoringReady();

// Проверяет завершенное окно активности и начинает следующее
void CheckHeartbeatWindow();

// Возвращает маску активности последнего завершенного окна
uint8_t GetLastHeartbeatMask();

// Получает сведения о свободной куче и минимальных остатках стеков
void GetMemoryInfo(MemoryInfo& info);

// Обновляет общий снимок использования памяти
void UpdateMemoryInfo();

// Копирует сохраненный снимок памяти и возвращает признак его готовности
bool ReadMemoryInfo(MemoryInfo& info);

// Фиксирует отказ задачи после повторной проверки таймаута heartbeat
void SetFault(TaskId id);

// Проверяет наличие активной ошибки
bool IsFaultActive();

// Возвращает текущий код ошибки
uint8_t GetFaultCode();

// Возвращает код ошибки из прерывания без блокировок и вызовов FreeRTOS
uint8_t ReadFaultCodeFromISR();

// Возвращает количество зарегистрированных аварий
uint32_t GetFaultCount();

// Переносит код ошибки и признак аварии в состояние контроллера
void SyncFaultState(ControllerState& state);

// Включает имитацию отказа указанной задачи через отключение ее heartbeat
bool InjectFault(int32_t taskNumber);

// Запрашивает восстановление после обнаруженного имитируемого отказа
bool RequestClearFault();

// Проверяет, ожидается ли завершение восстановления после CLEAR
bool IsRecoveryPending();

// Проверяет, требуется ли перезапуск контроллера
bool IsResetRequired();