# frame_codec

Бібліотека транспортного рівня для надійної передачі бінарних даних по байт-орієнтованому каналу (UART, SPI, I2C тощо).

## Формат фрейму

```
Вхід:         [ data: N байт ]
Перед COBS:   [ data: N байт ][ CRC32: 4 байти ]   = N+4 байти
Після COBS:   [ encoded bytes ][ 0x00 ]              = COBS(N+4) байти
```

- CRC32 рахується тільки від `data` (поліном `0x04C11DB7`, CRC-32/MPEG-2)
- CRC32 записується **big-endian** (MSB першим)
- `0x00` — єдиний роздільник фреймів; всередині COBS-даних `0x00` не зустрічається

## Структура файлів

```
frame_codec/
├── include/
│   └── frame_codec.h       ← єдиний публічний заголовок
└── src/
    ├── frame_codec.c       ← frame_encode / frame_decode
    ├── cobs.c              ← внутрішній COBS
    ├── cobs.h
    ├── crc32_soft.c        ← програмна реалізація CRC32 (weak symbol)
    └── crc32_soft.h
```

## API

```c
#include "frame_codec.h"

/* Кодує дані у COBS-фрейм з CRC32.
 * Повертає кількість байт у out (включно з 0x00 delimiter), або 0 при помилці. */
size_t frame_encode(const uint8_t *data, size_t len,
                    uint8_t *out, size_t out_size);

/* Декодує COBS-фрейм, перевіряє CRC32, повертає довжину даних, або 0 при помилці.
 * Працює з trailing 0x00 та без нього. */
size_t frame_decode(const uint8_t *frame, size_t frame_len,
                    uint8_t *out, size_t out_size);

/* CRC32 — weak symbol, можна замінити апаратною реалізацією. */
uint32_t frame_crc32(const uint8_t *data, size_t len);
```

Розмір вихідного буфера для `frame_encode`:

```c
uint8_t out[FRAME_ENCODED_SIZE(data_len)];
```

## Використання

```c
#include "frame_codec.h"

// --- Кодування ---
uint8_t payload[] = {0x01, 0x02, 0x00, 0x03};
uint8_t frame[FRAME_ENCODED_SIZE(sizeof(payload))];

size_t frame_len = frame_encode(payload, sizeof(payload), frame, sizeof(frame));
// frame_len > 0 при успіху; фрейм завершується 0x00

// --- Декодування ---
uint8_t out[64];
size_t out_len = frame_decode(frame, frame_len, out, sizeof(out));
// out_len == sizeof(payload) і out == payload при успіху
// out_len == 0 при помилці CRC або пошкодженому фреймі
```

## Інтеграція у проект

### CMake

```cmake
add_subdirectory(path/to/frame_codec)
target_link_libraries(your_target PRIVATE frame_codec)
```

Include path для `frame_codec.h` додається автоматично.

### Bare-metal Makefile

```makefile
SRCS   += path/to/frame_codec/src/frame_codec.c \
          path/to/frame_codec/src/cobs.c         \
          path/to/frame_codec/src/crc32_soft.c
CFLAGS += -Ipath/to/frame_codec/include
```

## Заміна CRC32 на апаратний

Додати один файл у **свій проект** (бібліотека не змінюється):

```c
/* stm32_crc.c — сильний символ замінює weak за замовчуванням */
#include "frame_codec.h"
#include <libopencm3/stm32/crc.h>

uint32_t frame_crc32(const uint8_t *data, size_t len)
{
    crc_reset();
    size_t i = 0;
    while (i + 4 <= len) {
        uint32_t w = ((uint32_t)data[i]   << 24) |
                     ((uint32_t)data[i+1] << 16) |
                     ((uint32_t)data[i+2] <<  8) |
                     ((uint32_t)data[i+3]);
        crc_calculate(w);
        i += 4;
    }
    if (i < len) {
        uint32_t w = 0; unsigned sh = 24;
        while (i < len) { w |= (uint32_t)data[i++] << sh; sh -= 8; }
        crc_calculate(w);
    }
    return CRC_DR;
}
```

Лінкер автоматично обирає сильний символ. Жодних `#ifdef`, покажчиків на функції або змін у бібліотеці не потрібно.

> **Примітка:** апаратний CRC32 (STM32) використовує єдиний глобальний периферійний блок і не є потоко-безпечним. Документуйте це обмеження у своєму проекті.

## Запуск тестів (хост)

```sh
make test
```

Потрібен `gcc` з підтримкою C18.

## Вимоги

| Параметр | Значення |
|---|---|
| Стандарт | C18 (`-std=c18`) |
| Динамічна пам'ять | Заборонена |
| Глобальний стан | Заборонений |
| Залежності | `stdint.h`, `stddef.h` |
| Платформи | Cortex-M MCU, Linux, Windows |
| Ендіанність CRC | Big-endian (MSB першим) |
| Toolchain | arm-none-eabi-gcc 8+, gcc 8+, clang 7+ |

## Поведінка при помилках

| Ситуація | Повертає |
|---|---|
| `out_size` замалий | `0` |
| `len == 0` | `0` |
| Пошкоджений COBS | `0` |
| CRC не збігається | `0` |
| `data == NULL` або `out == NULL` | `0` |
