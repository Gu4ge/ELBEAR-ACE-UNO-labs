#pragma once
#include <stdint.h>

// Медиана пяти отсчетов и сглаживание с весом нового значения 1/2
struct RangeFilter {
  uint16_t ring[5] = {}, value = 0;
  uint8_t pos = 0, count = 0;

  bool push(uint16_t mm) {
    ring[pos] = mm;
    pos = (pos + 1) % 5;
    if (count < 5) ++count;
    if (count < 5) return false;
    uint16_t sorted[5];
    for (int i = 0; i < 5; ++i) {
      int j = i;
      while (j && sorted[j-1] > ring[i]) {
        sorted[j] = sorted[j-1];
        --j;
      }
      sorted[j] = ring[i];
    }
    value = value ? (value + sorted[2] + 1) / 2 : sorted[2];
    return true;
  }
};

// Зоны 20 и 50 см с гистерезисом 5 см
inline int Zone(int previous, int mm) {
  if (mm <= 200 || (previous == 2 && mm < 250)) return 2;
  if (mm <= 500 || (previous && mm < 550)) return 1;
  return 0;
}

// ПИ-регулятор с ограничением накопления при насыщении
struct PiController {
  int32_t sum = 0;
  int update(int mm, int dtMs) {
    int error = 500 - mm;
    int32_t next = sum + error * dtMs;
    if (next > 800000) next = 800000;
    if (next < -800000) next = -800000;
    int output = 90 + error / 5 + next / 10000;
    if ((output <= 170 || error < 0) && (output >= 10 || error > 0)) sum = next;
    return output < 10 ? 10 : output > 170 ? 170 : output;
  }
};

inline int Slew(int angle, int target) {
  return angle < target ? angle + 1 : angle > target ? angle - 1 : angle;
}
