#include "Diagnostics.h"
#include "RTOSConfig.h"
#include "RTOS.h"

// Количество контролируемых задач
static constexpr uint8_t TASK_COUNT = static_cast<uint8_t>(TaskId::Count);

// Время последнего подтверждения активности каждой задачи в тиках
static TickType_t heartbeat[TASK_COUNT] = {};

// Начальный момент отсчета для контроля активности
static TickType_t startupTick = 0;

// Маска, в которой установлены биты всех задач
static constexpr uint8_t ALL_HEARTBEAT_BITS = static_cast<uint8_t>((1U << TASK_COUNT) - 1U);

static_assert(TASK_COUNT <= 8, "Heartbeat mask too small");

// Активность задач в текущем и последнем завершенном окне наблюдения
static uint8_t activityMask = 0;
static uint8_t lastActivityMask = 0;

// Начало окна наблюдения и признак его запуска
static TickType_t windowStart = 0;
static bool windowStarted = false;

// Последний сохраненный снимок использования памяти
static MemoryInfo memoryInfo = {};
static bool memoryInfoReady = false;

// Текущий код ошибки и количество зарегистрированных аварий
static volatile uint8_t faultCode = 0;
static uint32_t faultCount = 0;

// Номер задачи с имитируемым отказом и номер восстанавливаемой задачи
// Значение -1 означает отсутствие такой задачи
static int8_t injectedTask = -1;
static int8_t recoveringTask = -1;

// Признак необходимости перезапуска после реального отказа
static bool resetRequired = false;

// Фиксирует первую ошибку текущей аварии и увеличивает счетчик
// При реальном отказе запрещает восстановление через CLEAR
// Вызывается только внутри критической секции
static void LatchFault(uint8_t index, bool simulated) {
  if (faultCode == 0) {
    faultCode = index + 1;
    ++faultCount;
  }

  if (!simulated) {
    resetRequired = true;
    recoveringTask = -1;
  }
}

// Задает начальное время heartbeat всех задач и точку отсчета запуска
void InitHeartbeat() {
  startupTick = xTaskGetTickCount();

  for (uint8_t i = 0; i < TASK_COUNT; ++i) {
    heartbeat[i] = startupTick;
  }
}

// Обновляет время heartbeat и бит активности указанной задачи
// При имитации отказа этой задачи подтверждение не обновляется
void UpdateHeartbeat(TaskId id) {
  const uint8_t index = static_cast<uint8_t>(id);

  if (index >= TASK_COUNT)
    return;

  taskENTER_CRITICAL();

  if (injectedTask != static_cast<int8_t>(id)) {
    heartbeat[index] = xTaskGetTickCount();
    activityMask |= static_cast<uint8_t>(1U << index);
  }

  taskEXIT_CRITICAL();
}

// Проверяет, не превышено ли допустимое время без heartbeat задачи
bool CheckHeartbeat(TaskId id) {
  const uint8_t index = static_cast<uint8_t>(id);

  if (index >= TASK_COUNT)
    return false;

  taskENTER_CRITICAL();

  const TickType_t now = xTaskGetTickCount();
  const TickType_t lastHeartbeat = heartbeat[index];

  taskEXIT_CRITICAL();

  const TickType_t elapsed = now - lastHeartbeat;

  return elapsed <= HEARTBEAT_TIMEOUT;
}

// Проверяет окончание начального интервала 500 мс перед контролем задач
bool IsHeartbeatMonitoringReady() {
  return static_cast<TickType_t>(xTaskGetTickCount() - startupTick) >= HEARTBEAT_STARTUP_GRACE;
}

// Проверяет активность всех задач за полное окно наблюдения 200 мс
// После CLEAR снимает ошибку только при успешном восстановлении всех задач
void CheckHeartbeatWindow() {
  taskENTER_CRITICAL();

  const TickType_t now = xTaskGetTickCount();

  if (!windowStarted) {
    // Начинаем первое окно наблюдения
    windowStarted = true;
    windowStart = now;
    activityMask = 0;
  }
  else if (static_cast<TickType_t>(now - windowStart) >= HEARTBEAT_TIMEOUT) {
    // Сохраняем результат завершенного окна и начинаем следующее
    lastActivityMask = activityMask;
    activityMask = 0;
    windowStart = now;

    const uint8_t missing = static_cast<uint8_t>(ALL_HEARTBEAT_BITS & ~lastActivityMask);

    if (recoveringTask >= 0) {
      // После CLEAR проверяем и биты активности, и свежесть heartbeat
      uint8_t unhealthy = missing;

      for (uint8_t i = 0; i < TASK_COUNT; ++i) {
        if (static_cast<TickType_t>(now - heartbeat[i]) > HEARTBEAT_TIMEOUT) {
          unhealthy |= static_cast<uint8_t>(1U << i);
        }
      }

      if (unhealthy == 0 && !resetRequired) {
        faultCode = 0;
        recoveringTask = -1;
      }
      else {
        // Неудачное восстановление требует перезапуска
        for (uint8_t i = 0; i < TASK_COUNT; ++i) {
          if (unhealthy & (1U << i)) {
            LatchFault(i, false);
          }
        }

        recoveringTask = -1;
      }
    }
    else {
      // Регистрируем задачи без подтверждения активности
      for (uint8_t i = 0; i < TASK_COUNT; ++i) {
        if (missing & (1U << i)) {
          LatchFault(i, injectedTask == static_cast<int8_t>(i));
        }
      }
    }
  }

  taskEXIT_CRITICAL();
}

// Возвращает маску активности последнего завершенного окна наблюдения
uint8_t GetLastHeartbeatMask() {
  taskENTER_CRITICAL();
  const uint8_t mask = lastActivityMask;
  taskEXIT_CRITICAL();

  return mask;
}

// Получает свободный объем кучи и его минимальное наблюдавшееся значение
// Для каждой задачи получает минимальный остаток стека в элементах
void GetMemoryInfo(MemoryInfo& info) {
  info.freeHeap = xPortGetFreeHeapSize();

  static size_t minFreeHeap = SIZE_MAX;

  if (info.freeHeap < minFreeHeap) {
    minFreeHeap = info.freeHeap;
  }

  info.minFreeHeap = minFreeHeap;

  const TaskHandle_t handles[] = {
    inputHandle,
    patternHandle,
    actuatorHandle,
    diagnosticsHandle,
    telemetryHandle
  };

  for (uint8_t i = 0; i < TASK_COUNT; ++i) {
    info.stackFree[i] = uxTaskGetStackHighWaterMark(handles[i]);
  }
}

// Обновляет общий снимок использования памяти
void UpdateMemoryInfo() {
  MemoryInfo snapshot;

  GetMemoryInfo(snapshot);

  taskENTER_CRITICAL();

  memoryInfo = snapshot;
  memoryInfoReady = true;

  taskEXIT_CRITICAL();
}

// Копирует сохраненные сведения о памяти, если они уже получены
// Возвращает true при наличии готового снимка
bool ReadMemoryInfo(MemoryInfo& info) {
  taskENTER_CRITICAL();

  const bool ready = memoryInfoReady;

  if (ready) {
    info = memoryInfo;
  }

  taskEXIT_CRITICAL();

  return ready;
}

// Повторно проверяет таймаут heartbeat и при необходимости фиксирует отказ
// Для задачи, восстанавливаемой после CLEAR, ожидается проверка полного окна
void SetFault(TaskId id) {
  const uint8_t index = static_cast<uint8_t>(id);

  if (index >= TASK_COUNT)
    return;

  taskENTER_CRITICAL();

  const TickType_t now = xTaskGetTickCount();

  if (static_cast<TickType_t>(now - heartbeat[index]) > HEARTBEAT_TIMEOUT &&
      recoveringTask != static_cast<int8_t>(index)) {
    LatchFault(index, injectedTask == static_cast<int8_t>(index));
  }

  taskEXIT_CRITICAL();
}

// Возвращает код ошибки из обработчика прерывания без вызовов FreeRTOS
uint8_t ReadFaultCodeFromISR() {
  return faultCode;
}

// Проверяет наличие активной ошибки
bool IsFaultActive() {
  return GetFaultCode() != 0;
}

// Возвращает текущий код ошибки с защитой чтения
uint8_t GetFaultCode() {
  taskENTER_CRITICAL();

  const uint8_t code = faultCode;

  taskEXIT_CRITICAL();

  return code;
}

// Возвращает количество зарегистрированных аварий
uint32_t GetFaultCount() {
  taskENTER_CRITICAL();
  const uint32_t count = faultCount;
  taskEXIT_CRITICAL();

  return count;
}

// Переносит текущий код ошибки и признак аварии в состояние контроллера
void SyncFaultState(ControllerState& state) {
  const uint8_t code = GetFaultCode();

  state.faultCode = code;
  state.fault = (code != 0);
}

// Включает имитацию отказа указанной задачи путем отключения ее heartbeat
// Разрешает имитацию только при отсутствии ошибки и процесса восстановления
bool InjectFault(int32_t taskNumber) {
  if (taskNumber < 0 || taskNumber >= TASK_COUNT) {
    return false;
  }

  taskENTER_CRITICAL();

  const bool allowed = injectedTask == -1 &&
                       recoveringTask == -1 &&
                       !resetRequired &&
                       faultCode == 0;

  if (allowed) {
    injectedTask = static_cast<int8_t>(taskNumber);
  }

  taskEXIT_CRITICAL();

  return allowed;
}

// Начинает восстановление после обнаруженного имитируемого отказа
// Разрешает heartbeat и запускает новое окно наблюдения
// Сам код ошибки будет снят после успешной проверки этого окна
bool RequestClearFault() {
  taskENTER_CRITICAL();

  const bool allowed = !resetRequired &&
                       recoveringTask == -1 &&
                       injectedTask >= 0 &&
                       faultCode == injectedTask + 1;

  if (allowed) {
    recoveringTask = injectedTask;
    injectedTask = -1;
    activityMask = 0;
    windowStart = xTaskGetTickCount();
    windowStarted = true;
  }

  taskEXIT_CRITICAL();

  return allowed;
}

// Проверяет, ожидается ли завершение восстановления после CLEAR
bool IsRecoveryPending() {
  taskENTER_CRITICAL();
  const bool pending = recoveringTask >= 0;
  taskEXIT_CRITICAL();

  return pending;
}

// Проверяет, требуется ли перезапуск контроллера после реального отказа
bool IsResetRequired() {
  taskENTER_CRITICAL();
  const bool required = resetRequired;
  taskEXIT_CRITICAL();

  return required;
}