#pragma once

#include <Arduino_FreeRTOS.h>
#include <timers.h>
#include <queue.h>
#include <semphr.h>

// Дескрипторы пяти задач, определенные в RTOS.cpp
extern TaskHandle_t inputHandle;
extern TaskHandle_t patternHandle;
extern TaskHandle_t actuatorHandle;
extern TaskHandle_t diagnosticsHandle;
extern TaskHandle_t telemetryHandle;

// Очередь последнего кадра светодиодов
extern QueueHandle_t ledQueue;

// Общая очередь команд от кнопок и UART
extern QueueHandle_t commandQueue;

// Очередь ответов на UART-команды
extern QueueHandle_t responseQueue;

// Мьютекс для защиты общего состояния контроллера
extern SemaphoreHandle_t stateMutex;

// Программный таймер периодического вывода телеметрии
extern TimerHandle_t telemetryTimer;

// Создает очереди команд, кадров и ответов
bool InitQueues();

// Создает пять задач FreeRTOS
bool InitTasks();

// Создает мьютекс общего состояния
bool InitMutexes();

// Создает таймер телеметрии и передает запрос на его запуск
bool InitTimers();

// Опрашивает кнопки и формирует команды с подавлением дребезга
void TaskInput(void* pvParameters);

// Обрабатывает команды и рассчитывает кадры анимации
void TaskPattern(void* pvParameters);

// Передает кадры драйверу светодиодов и контролирует активность диагностики
void TaskActuator(void* pvParameters);

// Контролирует активность задач и использование памяти
void TaskDiagnostics(void* pvParameters);

// Принимает UART-команды и подготавливает ответы и телеметрию
void TaskTelemetry(void* pvParameters);