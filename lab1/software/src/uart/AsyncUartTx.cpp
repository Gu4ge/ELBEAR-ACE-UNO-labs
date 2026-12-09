#include <Arduino_FreeRTOS.h>
#include <uart_lib.h>

#include "AsyncUartTx.h"

// Кольцевой буфер данных для передачи по UART
UartTxBuffer uartTx;

// Разрешает прерывание готовности передатчика UART
// Критическая секция защищает изменение регистра от прерывания
void StartUartTx() {
  taskENTER_CRITICAL();
  UART_0->CONTROL1 |= UART_CONTROL1_TXEIE_M;
  taskEXIT_CRITICAL();
}

// Передает один байт из буфера, если передатчик UART готов
// Когда буфер пуст, отключает прерывание передачи
void ServiceUartTxInterrupt() {
  if ((UART_0->CONTROL1 & UART_CONTROL1_TXEIE_M) == 0 ||
      (UART_0->FLAGS & UART_FLAGS_TXE_M) == 0)
    return;

  uint8_t value;
  if (!uartTx.Peek(value)) {
    UART_0->CONTROL1 &= ~UART_CONTROL1_TXEIE_M;
    return;
  }

  UART_0->TXDATA = value;
  uartTx.Pop();

  if (uartTx.Size() == 0)
    UART_0->CONTROL1 &= ~UART_CONTROL1_TXEIE_M;
}