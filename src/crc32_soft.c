#include "../include/frame_codec.h"

/*
 * CRC-32/MPEG-2
 *   Polynomial : 0x04C11DB7 (non-reflected, MSB-first)
 *   Init       : 0xFFFFFFFF
 *   RefIn/Out  : false
 *   XorOut     : 0x00000000
 *
 * Matches the STM32 hardware CRC peripheral when bytes are fed
 * big-endian packed into 32-bit words with zero-padding of the
 * last partial word.  See frame_codec.h for the override mechanism.
 */
__attribute__((weak))
uint32_t frame_crc32(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFU;

    for (size_t i = 0; i < len; i++) {
        crc ^= (uint32_t)data[i] << 24;
        for (int bit = 0; bit < 8; bit++) {
            if (crc & 0x80000000U) {
                crc = (crc << 1) ^ 0x04C11DB7U;
            } else {
                crc <<= 1;
            }
        }
    }

    return crc;
}
