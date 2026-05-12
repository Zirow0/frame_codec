#ifndef CRC32_SOFT_H
#define CRC32_SOFT_H

/*
 * Software CRC-32/MPEG-2 implementation.
 * Declared publicly as frame_crc32() in frame_codec.h.
 * Defined with __attribute__((weak)) in crc32_soft.c so that a
 * user-supplied strong-symbol override (e.g. hardware CRC) wins at link time.
 */

#endif /* CRC32_SOFT_H */
