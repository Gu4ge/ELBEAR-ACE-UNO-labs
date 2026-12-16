#pragma once

#include "Types.h"

// Рассчитывает кадр плавной волны яркости
void CalculateWave(LedFrame& frame, const ControllerState& state, uint32_t elapsedMs);

// Рассчитывает кадр поочередного включения двух групп по два светодиода
void CalculateGroups(LedFrame& frame, const ControllerState& state, uint32_t elapsedMs);

// Рассчитывает кадр движущегося окна заданной ширины
void CalculateSlidingWindow(LedFrame& frame, const ControllerState& state, uint32_t elapsedMs);

// Рассчитывает кадр встречного движения двух светодиодов
void CalculateCollision(LedFrame& frame, const ControllerState& state, uint32_t elapsedMs);
