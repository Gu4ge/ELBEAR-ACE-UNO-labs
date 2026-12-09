#include "UartTxBuffer.h"
#include <string.h>

// Помещает строку целиком в кольцевой буфер без завершающего нулевого символа
// При нехватке места отклоняет сообщение и увеличивает счетчик потерь
// Запись выполняется только задачей Telemetry
bool UartTxBuffer::Enqueue(const char* text) {
  if (!text)
    return false;

  const size_t length = strlen(text);
  const uint32_t head = __atomic_load_n(&head_, __ATOMIC_RELAXED);
  const uint32_t tail = __atomic_load_n(&tail_, __ATOMIC_ACQUIRE);

  if (length > CAPACITY - (head - tail)) {
    ++droppedMessages_;
    return false;
  }

  for (size_t i = 0; i < length; ++i)
    data_[(head + i) & (CAPACITY - 1)] = static_cast<uint8_t>(text[i]);

  // Делаем данные доступными обработчику прерывания только после копирования всей строки
  __atomic_store_n(&head_, head + static_cast<uint32_t>(length), __ATOMIC_RELEASE);

  return true;
}

// Читает очередной байт без удаления из буфера
// Возвращает false, если буфер пуст
bool UartTxBuffer::Peek(uint8_t& value) const {
  const uint32_t tail = __atomic_load_n(&tail_, __ATOMIC_RELAXED);

  if (tail == __atomic_load_n(&head_, __ATOMIC_ACQUIRE))
    return false;

  value = data_[tail & (CAPACITY - 1)];

  return true;
}

// Удаляет очередной байт после передачи в регистр UART
// Чтение и удаление выполняются обработчиком прерывания
bool UartTxBuffer::Pop() {
  const uint32_t tail = __atomic_load_n(&tail_, __ATOMIC_RELAXED);

  if (tail == __atomic_load_n(&head_, __ATOMIC_ACQUIRE))
    return false;

  __atomic_store_n(&tail_, tail + 1, __ATOMIC_RELEASE);

  return true;
}

// Возвращает количество байтов, ожидающих передачи
uint16_t UartTxBuffer::Size() const {
  const uint32_t head = __atomic_load_n(&head_, __ATOMIC_RELAXED);
  const uint32_t tail = __atomic_load_n(&tail_, __ATOMIC_ACQUIRE);

  return static_cast<uint16_t>(head - tail);
}

// Возвращает количество свободных байтов в буфере
uint16_t UartTxBuffer::FreeSpace() const {
  return CAPACITY - Size();
}

// Возвращает количество сообщений, отклоненных из-за нехватки места
uint32_t UartTxBuffer::DroppedMessages() const {
  return droppedMessages_;
}