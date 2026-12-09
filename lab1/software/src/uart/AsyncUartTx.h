#pragma once

#include "UartTxBuffer.h"

// Общий буфер передачи UART, определенный в AsyncUartTx.cpp
extern UartTxBuffer uartTx;

// Разрешает прерывание готовности передатчика UART
void StartUartTx();

// Передаёт очередной байт из буфера при готовности UART
void ServiceUartTxInterrupt();