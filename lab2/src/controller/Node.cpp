#include <Arduino.h>
#include "Node.h"
#include "Regulator.h"
#include "Diagnostics.h"

namespace {
constexpr int TRIG = 7, ECHO = 8, PIR = 6, SERVO = 12;
constexpr uint32_t WARMUP = 60000, IDLE_MS = 30000;
// SG90 180 градусов, начальный диапазон импульсов при 50 Гц
constexpr int MIN_US = 1000, MAX_US = 2000;
NodeData data, published;
RangeFilter filter;
PiController regulator;
uint32_t started, lastMotion, quiet, highSince, lastPing;
volatile uint32_t pingUs;
constexpr uint32_t RANGE_WARN_MS = 300, RANGE_SAFE_MS = 2000;
uint32_t lossStartedMs;
bool rangeMissing = false;
int zone, manualAngle = 10;
bool manual, pingStarted, high, pirCalibrated;
constexpr uint32_t ECHO_TIMEOUT_US = 30000;
enum class Echo : uint8_t { Idle, WaitRise, WaitFall, Ready };
volatile Echo capture = Echo::Idle;
volatile uint32_t rise, width;
uint8_t currentAngle = 10;

// Фиксирует оба фронта ECHO без ожидания в задаче
void EchoEdge() {
  const uint32_t now = micros();
  if (capture == Echo::Idle || now - pingUs >= ECHO_TIMEOUT_US) return;
  if (digitalRead(ECHO)) {
    if (capture == Echo::WaitRise) {
      rise = now;
      capture = Echo::WaitFall;
    }
  } else if (capture == Echo::WaitFall) {
    width = now - rise;
    capture = Echo::Ready;
  }
}

// Проверяет готовность PIR по устойчивому низкому уровню после прогрева
void SamplePir(uint32_t now) {
  const int input = digitalRead(PIR);
  data.pirMs = now;
  if (input != LOW && input != HIGH) {
    data.pirOK = false;
    Alarm(7);
    return;
  }
  data.motion = input == HIGH;
  if (data.motion) {
    if (!high) highSince = now;
    quiet = lastMotion = now;
  }
  high = data.motion;
  if (!pirCalibrated) {
    if (now - started >= WARMUP && now - quiet >= 2000) {
      pirCalibrated = data.pirOK = true;
      lastMotion = now;
    } else if (now - started >= WARMUP + 30000) Alarm(7);
  }
  if (high && now - highSince >= 300000) {
    data.pirOK = false;
    Alarm(7);
  }
}

// Запускает очередной замер или обрабатывает готовый импульс
void SampleRange(uint32_t now) {
  if (pingStarted) {
    taskENTER_CRITICAL();
    bool done = capture == Echo::Ready;
    uint32_t us = width;
    bool expired = micros() - pingUs >= ECHO_TIMEOUT_US;
    if (done || expired) capture = Echo::Idle;
    taskEXIT_CRITICAL();
    if (!done && !expired) return;
    pingStarted = false;
    data.rangeMs = now;
    uint32_t mm = done && us <= 24000 ? (us * 343 + 1000) / 2000 : 0;
    data.raw = mm;
    if (mm < 20 || mm > 4000) {
      ++data.rangeErrors;
      data.rangeOK = false;
      // Начинаем отсчет только при первом пропуске
      if (!rangeMissing) {
        lossStartedMs = now;
        rangeMissing = true;
      }
    } else {
      rangeMissing = false;
      data.rangeOK = filter.push(mm);
      if (data.rangeOK) {
        data.mm = filter.value;
        zone = Zone(zone, data.mm);
      }
    }
  }
  const uint32_t interval = (zone || rangeMissing) ? 80 : data.eco ? 500 : 160;
  if (now - lastPing < interval) return;
  lastPing = now;
  pingStarted = true;
  taskENTER_CRITICAL();
  pingUs = micros();
  capture = Echo::WaitRise;
  digitalWrite(TRIG, HIGH);
  delayMicroseconds(12);
  digitalWrite(TRIG, LOW);
  taskEXIT_CRITICAL();
}

// Выбирает режим и вычисляет требуемый угол
void Decide(uint32_t now) {
  Mode old = data.mode;
  // Проверяем длительность потери сигнала каждый цикл управления
  const uint32_t lostMs = rangeMissing ? now - lossStartedMs : 0;
  if (lostMs >= RANGE_SAFE_MS) Alarm(6);
  const bool warning = lostMs >= RANGE_WARN_MS;
  data.eco = USE_PIR && !warning && !manual && data.pirOK && !zone && now - lastMotion >= IDLE_MS;
  if (IsFaultActive()) data.mode = Mode::Safe;
  else if ((USE_PIR && !data.pirOK) || !filter.value) data.mode = Mode::Init;
  else if (manual) data.mode = Mode::Manual;
  else if (warning) data.mode = Mode::Attention;
  else if (zone == 2) data.mode = Mode::Danger;
  else if (zone == 1) data.mode = Mode::Attention;
  else data.mode = Mode::Normal;
  if (data.mode != old) {
    data.eventMs = now;
    if (data.mode == Mode::Danger) ++data.dangers;
  }
  if (data.mode == Mode::Manual) data.target = manualAngle;
  else if (data.mode == Mode::Init || data.mode == Mode::Safe || data.eco)
    data.target = 10;
  else if (data.rangeOK) {
    data.target = regulator.update(data.mm, 20);
    return;
  } else return;
  regulator.sum = 0;
}
}

void InitNode() {
  pinMode(TRIG, OUTPUT);
  digitalWrite(TRIG, LOW);
  pinMode(ECHO, INPUT);
  if (USE_PIR) pinMode(PIR, INPUT);
  attachInterrupt(digitalPinToInterrupt(ECHO), EchoEdge, CHANGE);
  analogWriteResolution(12);
  analogWriteFrequency(50);
  started = quiet = lastMotion = millis();
}

// Выполняется только в TaskPattern
void ControlStep() {
  uint32_t now = millis();
  if (!IsFaultActive()) {
    if (USE_PIR) SamplePir(now);
    SampleRange(now);
  }
  Decide(now);
  taskENTER_CRITICAL();
  published = data;
  taskEXIT_CRITICAL();
}

NodeData ReadNode() {
  taskENTER_CRITICAL();
  NodeData result = published;
  result.angle = currentAngle;
  taskEXIT_CRITICAL();
  if (IsFaultActive()) {
    result.mode = Mode::Safe;
    result.target = 10;
    result.eco = false;
  }
  return result;
}

// Изменяет задание на один градус за шаг, фактическое положение не измеряется
static void UpdateServo() {
  static int previous = -1;
  static uint32_t last;
  uint32_t now = micros();
  if (previous >= 0 && now - last < 10000) return;
  last = now;
  taskENTER_CRITICAL();
  currentAngle = Slew(currentAngle, IsFaultActive() ? 10 : published.target);
  int angle = currentAngle;
  taskEXIT_CRITICAL();
  if (angle == previous) return;
  previous = angle;
  uint32_t us = MIN_US + (MAX_US - MIN_US) * angle / 180;
  analogWrite(SERVO, (us * 4095UL + 10000) / 20000);
}

// Не допускает одновременную запись ШИМ из Actuator и резервного вызова Diagnostics
void ServoStep() {
  vTaskSuspendAll();
  UpdateServo();
  xTaskResumeAll();
}

// Обрабатывает команды датчиков и ручного управления
bool NodeCommand(const Command& cmd) {
  if (IsFaultActive()) return false;
  if (!USE_PIR && cmd.value == 7 &&
      (cmd.type == CommandType::Calibrate || cmd.type == CommandType::SensorFault)) return false;
  switch (cmd.type) {
    case CommandType::AutoManual:
      if ((USE_PIR && !data.pirOK) || !filter.value) return false;
      manual = cmd.value == 2 ? !manual : cmd.value == 1;
      if (manual) manualAngle = ReadNode().angle;
      return true;
    case CommandType::Angle:
      if (cmd.value < 10 || cmd.value > 170) {
        ++data.angleErrors;
        return false;
      }
      if (!manual) return false;
      manualAngle = cmd.value;
      return true;
    case CommandType::SensorFault:
      if (cmd.value == 6) data.rangeOK = false;
      else data.pirOK = false;
      Alarm(cmd.value);
      return true;
    case CommandType::Calibrate:
      manual = false;
      if (cmd.value == 6) {
        zone = 0;
        // Отбрасываем незавершенный замер, сохраняя таймер потери сигнала
        taskENTER_CRITICAL();
        capture = Echo::Idle;
        taskEXIT_CRITICAL();
        pingStarted = false;
        data.raw = 0;
        data.rangeMs = 0;
        filter = RangeFilter{};
        data.rangeOK = false;
        data.mm = 0;
      } else {
        started = quiet = millis();
        pirCalibrated = data.pirOK = false;
      }
      return true;
    default: return false;
  }
}

const char* ModeName(Mode mode) {
  static const char* names[] = {"Init","Normal","Attention","Danger","Manual","Safe"};
  return names[static_cast<int>(mode)];
}

// В штатном режиме сохраняет эффект ЛР1
void Indicate(LedFrame& frame, uint8_t brightness) {
  if (data.mode == Mode::Normal && !data.eco) return;
  uint32_t now = millis();
  uint8_t mask = 0;
  switch (data.mode) {
    case Mode::Init:      mask = 1U << ((now / 250) % LED_COUNT); break;
    case Mode::Normal:    mask = now % 2000 < 100 ? 1 : 0; break;
    case Mode::Attention: mask = (now / 400) % 2 ? 3 : 12; break;
    case Mode::Danger:    mask = (now / 150) % 2 ? 15 : 0; break;
    case Mode::Manual:    mask = 9; break;
    case Mode::Safe:      return;
  }
  for (int i = 0; i < LED_COUNT; ++i)
    frame.levels[i] = mask & (1 << i) ? MAX_LED_LEVEL * brightness / 100 : 0;
}

