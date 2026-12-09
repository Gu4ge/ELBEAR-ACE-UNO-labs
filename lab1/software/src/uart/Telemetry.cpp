#include <Arduino.h>
#include "Telemetry.h"
#include "TelemetryOutput.h"
#include "Protocol.h"
#include "Diagnostics.h"
#include "RTOS.h"
#include "RTOSConfig.h"
#include "AsyncUartTx.h"

// Внутренние данные и функции доступны только в этом файле
namespace {

// Этапы обработки UART-команды
enum class CommandPhase : uint8_t {
  Idle,                   // Готовность принять новую команду
  WaitingResponse,        // Ожидание ответа от TaskPattern
  WaitingLateResponse,    // Ожидание ответа после сообщения о таймауте
  ReportingLateResponse,  // Вывод сообщения о запоздалом ответе
  SendingResponse         // Помещение ответа в буфер передачи
};

// Данные приема команды и подготовки ответа
struct TelemetryState {
  CommandPhase phase = CommandPhase::Idle;
  char line[UART_BUFFER_SIZE] = {};
  uint8_t length = 0;
  bool overflow = false;
  bool readyReported = false;
  uint8_t lastFaultCode = 0;
  TickType_t commandSentTick = 0;
  StatusSection statusSection = StatusSection::State;
  Command command;
  CommandResponse response;
};

// Постоянные данные хранятся вне стека задачи
TelemetryState state;

// Однократно помещает сообщение READY в буфер передачи
// При нехватке места повторяет попытку в следующей итерации
void ReportStartup() {
  if (!state.readyReported)
    state.readyReported = QueueText("READY\r\n");
}

// Сообщает об изменении кода ошибки или снятии аварии
void ReportFaultChanges() {
  const uint8_t code = GetFaultCode();

  if (code != state.lastFaultCode && QueueFaultChange(code))
    state.lastFaultCode = code;
}

// Помещает результат команды в буфер передачи
// Для STATUS выполняет поэтапный вывод состояния и измерений
// Возвращает true, когда весь ответ помещен в буфер
bool QueueCommandResult() {
  if (!state.response.success)
    return QueueText("ERROR: Command rejected\r\n");

  if (state.response.type == CommandType::GetStatus)
    return ProcessStatusOutput(state.statusSection, state.response.state);

  if (state.response.type == CommandType::Clear)
    return QueueText("OK: CLEAR accepted\r\n");

  return QueueText("OK\r\n");
}

// Получает ответ от TaskPattern и продолжает его вывод
// Запоздалый ответ предваряет сообщением LATE RESPONSE
void ProcessCommandResponse() {
  const bool sending = state.phase == CommandPhase::ReportingLateResponse ||
                       state.phase == CommandPhase::SendingResponse;

  if (!sending && xQueueReceive(responseQueue, &state.response, 0) == pdPASS) {
    state.phase = state.phase == CommandPhase::WaitingLateResponse
      ? CommandPhase::ReportingLateResponse
      : CommandPhase::SendingResponse;

    state.statusSection = StatusSection::State;
  }

  if (state.phase == CommandPhase::ReportingLateResponse) {
    if (!QueueText("LATE RESPONSE\r\n"))
      return;

    state.phase = CommandPhase::SendingResponse;
  }

  if (state.phase == CommandPhase::SendingResponse && QueueCommandResult())
    state.phase = CommandPhase::Idle;
}

// Сообщает о превышении времени ожидания ответа
// После таймаута продолжает ждать результат ранее отправленной команды
void CheckResponseTimeout() {
  if (state.phase != CommandPhase::WaitingResponse)
    return;

  const TickType_t elapsed = xTaskGetTickCount() - state.commandSentTick;

  if (elapsed >= COMMAND_RESPONSE_TIMEOUT &&
      QueueText("ERROR: Response timeout\r\n"))
    state.phase = CommandPhase::WaitingLateResponse;
}

// Проверяет завершенную строку и отправляет команду в общую очередь
// Сообщает об ошибке формата, переполнении или занятости контроллера
// После обработки очищает состояние приема строки
void SubmitLine() {
  if (state.overflow) {
    QueueText("ERROR: Buffer overflow\r\n");
  } else if (state.length > 0) {
    state.line[state.length] = '\0';

    if (!ParseCommand(state.line, state.command)) {
      QueueText("ERROR: Invalid command\r\n");
    } else if (state.phase != CommandPhase::Idle) {
      QueueText("ERROR: Controller busy\r\n");
    } else {
      state.command.source = CommandSource::UART;

      if (xQueueSend(commandQueue, &state.command, 0) != pdPASS) {
        QueueText("ERROR: Command queue full\r\n");
      } else {
        state.phase = CommandPhase::WaitingResponse;
        state.commandSentTick = xTaskGetTickCount();
      }
    }
  }

  state.length = 0;
  state.overflow = false;
}

// Читает ограниченное количество байтов UART и собирает строку команды
// При получении символа конца строки передает ее в SubmitLine
void ReadCommands() {
  for (uint8_t i = 0; i < UART_RX_LIMIT && Serial.available() > 0; ++i) {
    // Оставляем место в буфере передачи для возможного сообщения об ошибке
    if (uartTx.FreeSpace() < 64)
      break;

    const int received = Serial.read();

    if (received < 0)
      break;

    const char ch = static_cast<char>(received);

    if (ch == '\r' || ch == '\n') {
      SubmitLine();
    } else if (!state.overflow) {
      if (ch != '\0' && state.length < UART_BUFFER_SIZE - 1)
        state.line[state.length++] = ch;
      else
        state.overflow = true;
    }
  }
}

// Принимает уведомление таймера без ожидания
// Выводит периодическую телеметрию, если обработка команды не выполняется
void SendPeriodicTelemetry() {
  if (ulTaskNotifyTake(pdTRUE, 0) > 0 && state.phase == CommandPhase::Idle)
    QueuePeriodicState();
}
}

// Выполняет один проход обработки UART, ответов и периодической телеметрии
void ProcessTelemetry() {
  ReportStartup();
  ReportFaultChanges();
  ProcessCommandResponse();
  CheckResponseTimeout();
  ReadCommands();
  SendPeriodicTelemetry();
}