#include "Controller.h"

// Общее состояние контроллера с начальными значениями из ControllerState
ControllerState controllerState;

// Изменяет общий период двух групп, по возможности сохраняя соотношение их длительностей
// Время каждой группы ограничивается допустимыми границами
static void SetGroupPeriod(ControllerState& state, uint32_t period) {
  const uint32_t oldGroupPeriod = state.group1PeriodMs + state.group2PeriodMs;

  uint32_t group1 = period * state.group1PeriodMs / oldGroupPeriod;

  if (group1 < MIN_GROUP_PERIOD_MS)
    group1 = MIN_GROUP_PERIOD_MS;

  if (group1 > period - MIN_GROUP_PERIOD_MS)
    group1 = period - MIN_GROUP_PERIOD_MS;

  if (group1 > MAX_GROUP_PERIOD_MS)
    group1 = MAX_GROUP_PERIOD_MS;

  if (period - group1 > MAX_GROUP_PERIOD_MS)
    group1 = period - MAX_GROUP_PERIOD_MS;

  state.group1PeriodMs = group1;
  state.group2PeriodMs = period - group1;
}

// Устанавливает период анимации и согласует с ним длительности двух групп
static void SetPeriod(ControllerState& state, uint32_t period) {
  SetGroupPeriod(state, period);

  state.periodMs = period;
}

// Проверяет команду и изменяет переданное состояние контроллера
// Возвращает true при успешной обработке и false при отказе
// Команды FAULT и CLEAR обрабатываются отдельно в TaskPattern
bool ProcessCommand(ControllerState& state, const Command& cmd) {
  // При аварии разрешаем только запрос состояния
  if (state.fault && cmd.type != CommandType::GetStatus) {
    return false;
  }

  switch (cmd.type) {
    // Выбор одного из четырех режимов по номеру
    case CommandType::SetMode:
      {
        if (cmd.value < 0 || cmd.value > 3)
          return false;

        state.mode = static_cast<PatternMode>(cmd.value);

        return true;
      }

    // Переключение на следующий режим с возвратом от последнего к первому
    case CommandType::NextMode:
      {
        uint8_t mode = static_cast<uint8_t>(state.mode);

        state.mode = static_cast<PatternMode>((mode + 1) % 4);

        return true;
      }

    // Установка периода анимации через UART в допустимом диапазоне
    case CommandType::SetSpeed:
      {
        if (cmd.value < static_cast<int32_t>(MIN_PERIOD_MS) ||
            cmd.value > static_cast<int32_t>(MAX_PERIOD_MS)) {
          return false;
        }

        SetPeriod(state, cmd.value);

        return true;
      }

    // Выбор кнопкой следующего более быстрого периода
    // После самого быстрого значения выбирается самый медленный период
    case CommandType::NextSpeed:
      {
        const uint32_t current = GetAnimationPeriod(state);
        uint32_t period = BUTTON_SPEED_PERIODS_MS[0];

        for (const uint32_t preset : BUTTON_SPEED_PERIODS_MS) {
          if (preset < current) {
            period = preset;
            break;
          }
        }

        // В режиме групп меняем только длительности двух групп
        if (state.mode == PatternMode::Groups) {
          SetGroupPeriod(state, period);
        } else {
          SetPeriod(state, period);
        }

        return true;
      }

    // Установка ограничения максимальной яркости от 0 до 100 процентов
    case CommandType::SetBrightness:
      {
        if (cmd.value < 0 || cmd.value > 100)
          return false;

        state.brightness = cmd.value;

        return true;
      }

    // Подтверждение запроса состояния без изменения параметров
    // Сам вывод выполняется задачей Telemetry
    case CommandType::GetStatus:
      {
        return true;
      }

    // Отказ для команд, которые эта функция не обрабатывает
    default:
      return false;
  }
}

// Возвращает полный период текущего алгоритма
// Для режима групп это сумма времени включения обеих групп
uint32_t GetAnimationPeriod(const ControllerState& state) {
  if (state.mode == PatternMode::Groups) {
    return state.group1PeriodMs + state.group2PeriodMs;
  }

  return state.periodMs;
}

// Обновляет время внутри цикла анимации после изменения настроек
void UpdateAnimationPhase(
  const ControllerState& oldState,
  const ControllerState& newState,
  uint32_t& elapsedMs) {

  // При смене режима начинаем новую анимацию с начала
  if (oldState.mode != newState.mode) {
    elapsedMs = 0;
    return;
  }

  const uint32_t oldPeriod = GetAnimationPeriod(oldState);

  const uint32_t newPeriod = GetAnimationPeriod(newState);

  // При изменении периода сохраняем относительное положение внутри цикла
  if (oldPeriod != newPeriod) {
    elapsedMs = (elapsedMs % oldPeriod) * newPeriod / oldPeriod;
  }
}