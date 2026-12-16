#include <Arduino.h>
#include "Node.h"
#include <stdarg.h>
#include "TelemetryOutput.h"
#include "TelemetryFormat.h"
#include "AsyncUartTx.h"
#include "Buttons.h"
#include "Controller.h"
#include "Diagnostics.h"
#include "Timing.h"
#include "RTOS.h"

// Общий буфер форматирования, используется только задачей Telemetry
static char formatBuffer[256] = {};

// Количество ошибок формирования текста
static uint32_t formatErrors = 0;

// Помещает текст в буфер UART и разрешает прерывание передачи
// Возвращает true, если текст удалось поместить целиком
bool QueueText(const char* text) {
  const bool queued = uartTx.Enqueue(text);

  if (queued)
    StartUartTx();

  return queued;
}

// Формирует строку из формата и аргументов, затем передает ее в буфер UART
// При ошибке форматирования увеличивает счетчик
static bool QueueFormatted(const char* format, ...) {
  va_list args;

  va_start(args, format);

  const bool formatted = FormatTelemetry(formatBuffer, sizeof(formatBuffer), format, args);

  va_end(args);

  if (!formatted) {
    ++formatErrors;

    return false;
  }

  return QueueText(formatBuffer);
}

// Возвращает текстовое название режима анимации
static const char* GetModeName(PatternMode mode) {
  switch (mode) {
    case PatternMode::Wave:
      return "Wave";

    case PatternMode::Groups:
      return "Groups";

    case PatternMode::SlidingWindow:
      return "SlidingWindow";

    case PatternMode::Collision:
      return "Collision";

    default:
      return "Unknown";
  }
}

// Возвращает текстовое название задачи по ее идентификатору
static const char* GetTaskName(TaskId id) {
  switch (id) {
    case TaskId::Input:
      return "Input";

    case TaskId::Pattern:
      return "Pattern";

    case TaskId::Actuator:
      return "Actuator";

    case TaskId::Diagnostics:
      return "Diagnostics";

    case TaskId::Telemetry:
      return "Telemetry";

    default:
      return "Unknown";
  }
}

// Выводит параметры контроллера и состояние ошибки для STATUS
// noinline запрещает встраивание функции, сохраняя отдельный кадр стека
static __attribute__((noinline)) bool PrintControllerState(
  const ControllerState& state) {
  return QueueFormatted(
    "MODE: %u (%s)\r\n"
    "PERIOD: %lu ms\r\n"
    "BRIGHTNESS: %u%%\r\n"
    "WINDOW: %u\r\n"
    "DIRECTION: %s\r\n"
    "GROUP1: %lu ms\r\n"
    "GROUP2: %lu ms\r\n"
    "FAULT: %s\r\n"
    "FAULT_CODE: %u\r\n",
    static_cast<unsigned int>(state.mode),
    GetModeName(state.mode),
    static_cast<unsigned long>(GetAnimationPeriod(state)),
    static_cast<unsigned int>(state.brightness),
    static_cast<unsigned int>(state.windowWidth),
    state.reverse ? "Reverse" : "Forward",
    static_cast<unsigned long>(state.group1PeriodMs),
    static_cast<unsigned long>(state.group2PeriodMs),
    state.fault ? "YES" : "NO",
    static_cast<unsigned int>(state.faultCode));
}

// Выводит свободный объем кучи в байтах и минимальные остатки стеков в элементах
static __attribute__((noinline)) bool PrintMemoryInfo(
  const MemoryInfo& info) {
  return QueueFormatted("MEM HEAP=%lu MIN_HEAP=%lu "
                        "STACK=%lu,%lu,%lu,%lu,%lu\r\n",
                        static_cast<unsigned long>(info.freeHeap),
                        static_cast<unsigned long>(info.minFreeHeap),
                        static_cast<unsigned long>(info.stackFree[0]),
                        static_cast<unsigned long>(info.stackFree[1]),
                        static_cast<unsigned long>(info.stackFree[2]),
                        static_cast<unsigned long>(info.stackFree[3]),
                        static_cast<unsigned long>(info.stackFree[4]));
}

// Выводит временные характеристики указанной задачи
// При отсутствии измерений сообщает NOT_READY
static __attribute__((noinline)) bool PrintTimingInfo(TaskId id) {
  // Снимок измерений хранится вне стека задачи
  static TimingInfo info;

  if (!ReadTimingInfo(id, info))
    return QueueFormatted("TIME %s N=0 NOT_READY\r\n", GetTaskName(id));

  return QueueFormatted("TIME %s N=%lu MIN=%lu AVG=%lu "
                        "MAX=%lu JIT_REL=%lu TICK=%lu MISS=%lu\r\n",
                        GetTaskName(id),
                        static_cast<unsigned long>(info.iterations),
                        static_cast<unsigned long>(info.minExecutionUs),
                        static_cast<unsigned long>(GetAverageExecutionTime(info)),
                        static_cast<unsigned long>(info.maxExecutionUs),
                        static_cast<unsigned long>(info.maxJitterUs),
                        static_cast<unsigned long>(info.maxReleaseDelayTicks),
                        static_cast<unsigned long>(info.deadlineMisses));
}

// Выводит маску активности, счетчик аварий
// и признак необходимости перезапуска, а также потери команд кнопок
static __attribute__((noinline)) bool PrintDiagnostics() {
  return QueueFormatted("DIAG HB=0x%02X ERRORS=%lu RESET=%u BTN_DROP=%lu\r\n",
                        static_cast<unsigned int>(GetLastHeartbeatMask()),
                        static_cast<unsigned long>(GetFaultCount()),
                        static_cast<unsigned int>(IsResetRequired()),
                        static_cast<unsigned long>(GetDroppedButtonCommands()));
}

// Выводит количество сообщений, не помещенных в буфер UART, и ошибок форматирования
static __attribute__((noinline)) bool PrintTxInfo() {
  return QueueFormatted("UART DROP=%lu FMT_ERR=%lu\r\n",
                        static_cast<unsigned long>(uartTx.DroppedMessages()),
                        static_cast<unsigned long>(formatErrors));
}

// Помещает в буфер сообщение о первой аварии до сброса платы
bool QueueFaultChange(uint8_t faultCode) {
  return QueueFormatted("ALARM Safe CODE=%u RESET REQUIRED\r\n", unsigned(faultCode));
}

// Помещает в буфер один раздел ответа STATUS за один вызов
// Возвращает true только после помещения завершающего OK
bool ProcessStatusOutput(StatusSection& section, ControllerState& state) {
  // Ожидаем достаточно места для самого длинного блока форматированного текста
  if (uartTx.FreeSpace() < sizeof(formatBuffer) - 1)
    return false;

  static MemoryInfo memory;
  bool queued = false;

  switch (section) {
    case StatusSection::State:
      SyncFaultState(state);
      queued = PrintControllerState(state);
      break;

    case StatusSection::Diagnostics:
      queued = PrintDiagnostics();
      break;

    case StatusSection::Memory:
      queued = ReadMemoryInfo(memory)
        ? PrintMemoryInfo(memory)
        : QueueText("MEM NOT_READY\r\n");
      break;

    case StatusSection::Sensors: {
      static NodeData n;
      n = ReadNode();
      queued = QueueFormatted("FSM=%s ANGLE=%u TARGET=%u ECO=%u EVENT_MS=%lu DANGERS=%lu\r\n"
                              "RAW_MM=%u MM=%u RANGE_OK=%u RANGE_MS=%lu PIR_SRC=%s PIR=%u PIR_OK=%u PIR_MS=%lu RANGE_ERR=%lu ANGLE_ERR=%lu\r\n",
                              ModeName(n.mode), unsigned(n.angle), unsigned(n.target), unsigned(n.eco),
                              (unsigned long)n.eventMs, (unsigned long)n.dangers,
                              unsigned(n.raw), unsigned(n.mm), unsigned(n.rangeOK), (unsigned long)n.rangeMs,
                              USE_PIR ? "HC-SR505" : "OFF", unsigned(n.motion), unsigned(n.pirOK), (unsigned long)n.pirMs, (unsigned long)n.rangeErrors, (unsigned long)n.angleErrors);
      break;
    }
    case StatusSection::TimingInput:
    case StatusSection::TimingPattern:
    case StatusSection::TimingActuator:
    case StatusSection::TimingDiagnostics:
    case StatusSection::TimingTelemetry:
      queued = PrintTimingInfo(static_cast<TaskId>(
        static_cast<uint8_t>(section) -
        static_cast<uint8_t>(StatusSection::TimingInput)));
      break;

    case StatusSection::Uart:
      queued = PrintTxInfo();
      break;

    case StatusSection::Done:
      return QueueText("OK\r\n");
  }

  // Переходим к следующему разделу только после успешного помещения текущего
  if (queued)
    section = static_cast<StatusSection>(static_cast<uint8_t>(section) + 1);

  return false;
}

// Получает снимок состояния под мьютексом и формирует краткую телеметрию
// При нехватке места или занятости мьютекса пропускает вывод без ожидания
void QueuePeriodicState() {
  if (uartTx.FreeSpace() < sizeof(formatBuffer) - 1)
    return;

  static ControllerState snapshot;

  if (xSemaphoreTake(stateMutex, 0) != pdTRUE)
    return;

  snapshot = controllerState;
  xSemaphoreGive(stateMutex);

  SyncFaultState(snapshot);

  static NodeData n;
  n = ReadNode();
  QueueFormatted("TEL %s MM=%u PIR=%s ANG=%u ECO=%u MODE=%u PERIOD=%lu BRIGHT=%u FAULT=%u HB=0x%02X\r\n",
                 ModeName(n.mode), unsigned(n.mm), USE_PIR ? (n.motion ? "1" : "0") : "OFF", unsigned(n.angle), unsigned(n.eco),
                 static_cast<unsigned int>(snapshot.mode),
                 static_cast<unsigned long>(GetAnimationPeriod(snapshot)),
                 static_cast<unsigned int>(snapshot.brightness),
                 static_cast<unsigned int>(snapshot.faultCode),
                 static_cast<unsigned int>(GetLastHeartbeatMask()));
}

