#pragma once

#include "Types.h"

// Общее состояние контроллера, определенное в Controller.cpp
extern ControllerState controllerState;

// Проверяет команду и изменяет переданное состояние контроллера
// Возвращает true при успешной обработке и false при отказе
bool ProcessCommand(ControllerState& state, const Command& cmd);

// Возвращает полный период текущего алгоритма в мc
uint32_t GetAnimationPeriod(const ControllerState& state);

// Пересчитывает фазу при изменении периода или сбрасывает ее при смене режима
void UpdateAnimationPhase(const ControllerState& oldState, const ControllerState& newState, uint32_t& elapsedMs);