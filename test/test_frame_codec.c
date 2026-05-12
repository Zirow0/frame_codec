#include <stdio.h>
#include <string.h>
#include <stdint.h>

#include "frame_codec.h"

/* ------------------------------------------------------------------ */
static int s_run    = 0;
static int s_passed = 0;

#define CHECK(cond, msg)                                                \
    do {                                                                \
        s_run++;                                                        \
        if (cond) {                                                     \
            s_passed++;                                                 \
            printf("  PASS  %s\n", (msg));                             \
        } else {                                                        \
            printf("  FAIL  %s  [line %d]\n", (msg), __LINE__);       \
        }                                                               \
    } while (0)

/* ------------------------------------------------------------------ helpers */

#define MAX_DATA   255
#define MAX_FRAME  FRAME_ENCODED_SIZE(MAX_DATA)

static void fill_counter(uint8_t *buf, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        buf[i] = (uint8_t)(i & 0xFF);
    }
}

/* Sparse zeros: one every 7 bytes */
static void fill_with_zeros(uint8_t *buf, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        buf[i] = (i % 7 == 0) ? 0x00 : (uint8_t)(0x11 + (i & 0xFF));
    }
}

/* Returns 1 if no 0x00 exists in frame[0 .. len-2] (all but trailing delimiter) */
static int no_zero_inside(const uint8_t *frame, size_t len)
{
    for (size_t i = 0; i + 1 < len; i++) {
        if (frame[i] == 0x00) return 0;
    }
    return 1;
}

/* ------------------------------------------------------------------ tests */

static void test_roundtrip(const uint8_t *data, size_t len,
                           const char *enc_label, const char *dec_label)
{
    uint8_t frame[MAX_FRAME];
    uint8_t out[MAX_DATA];

    size_t flen = frame_encode(data, len, frame, sizeof(frame));
    CHECK(flen > 0, enc_label);

    size_t dlen = frame_decode(frame, flen, out, sizeof(out));
    CHECK(dlen == len && memcmp(data, out, len) == 0, dec_label);
}

/* --- Round-trip ---------------------------------------------------- */
static void suite_roundtrip(void)
{
    printf("\n[Round-trip]\n");

    /* Minimum: 1 byte */
    { uint8_t d[1] = {0x42};
      test_roundtrip(d, 1, "encode len=1", "decode len=1"); }

    /* All-zero data */
    { uint8_t d[20]; memset(d, 0x00, sizeof d);
      test_roundtrip(d, sizeof d, "encode all-zeros", "decode all-zeros"); }

    /* All-0xFF data */
    { uint8_t d[20]; memset(d, 0xFF, sizeof d);
      test_roundtrip(d, sizeof d, "encode all-0xFF", "decode all-0xFF"); }

    /* Counter data, various sizes */
    { uint8_t d[10];  fill_counter(d, sizeof d);
      test_roundtrip(d, sizeof d, "encode counter len=10", "decode counter len=10"); }
    { uint8_t d[100]; fill_counter(d, sizeof d);
      test_roundtrip(d, sizeof d, "encode counter len=100", "decode counter len=100"); }

    /* Maximum: 255 bytes */
    { uint8_t d[255]; fill_counter(d, sizeof d);
      test_roundtrip(d, sizeof d, "encode counter len=255", "decode counter len=255"); }

    /* Data with scattered 0x00 bytes */
    { uint8_t d[50]; fill_with_zeros(d, sizeof d);
      test_roundtrip(d, sizeof d, "encode sparse-zeros len=50", "decode sparse-zeros len=50"); }
}

/* --- 0x00 inside COBS frame --------------------------------------- */
static void suite_no_zero_inside(void)
{
    printf("\n[No 0x00 inside COBS data]\n");

    uint8_t data[30];
    fill_with_zeros(data, sizeof data);

    uint8_t frame[MAX_FRAME];
    size_t flen = frame_encode(data, sizeof data, frame, sizeof frame);

    CHECK(flen > 0,                       "encode with zeros in data");
    CHECK(no_zero_inside(frame, flen),    "no 0x00 in COBS payload");
    CHECK(frame[flen - 1] == 0x00,        "trailing 0x00 delimiter present");
}

/* --- Error / boundary cases --------------------------------------- */
static void suite_errors(void)
{
    printf("\n[Error cases]\n");

    uint8_t data[10];
    fill_counter(data, sizeof data);

    uint8_t frame[MAX_FRAME];
    uint8_t out[MAX_DATA];

    size_t flen = frame_encode(data, sizeof data, frame, sizeof frame);

    /* encode: NULL / empty */
    CHECK(frame_encode(NULL,  10,          frame, sizeof frame) == 0, "encode NULL data → 0");
    CHECK(frame_encode(data,  sizeof data, NULL,  sizeof frame) == 0, "encode NULL out  → 0");
    CHECK(frame_encode(data,  0,           frame, sizeof frame) == 0, "encode len=0     → 0");

    /* encode: output buffer too small */
    CHECK(frame_encode(data, sizeof data, frame,
                       FRAME_ENCODED_SIZE(sizeof data) - 1) == 0,
          "encode out_size too small → 0");

    /* decode: NULL / empty */
    CHECK(frame_decode(NULL,  flen, out, sizeof out) == 0, "decode NULL frame    → 0");
    CHECK(frame_decode(frame, flen, NULL, sizeof out) == 0, "decode NULL out      → 0");
    CHECK(frame_decode(frame, 0,    out, sizeof out) == 0, "decode frame_len=0   → 0");

    /* decode: output buffer too small for the payload */
    CHECK(frame_decode(frame, flen, out, sizeof data - 1) == 0,
          "decode out_size too small → 0");
}

/* --- Corrupted frame ---------------------------------------------- */
static void suite_corrupted(void)
{
    printf("\n[Corrupted frame]\n");

    /* Flip every individual byte (except the trailing 0x00) and
     * confirm that decode always returns 0. */
    uint8_t data[20];
    fill_counter(data, sizeof data);

    uint8_t frame[MAX_FRAME];
    size_t flen = frame_encode(data, sizeof data, frame, sizeof frame);

    int all_detected = 1;
    for (size_t i = 0; i + 1 < flen; i++) {   /* skip trailing delimiter */
        uint8_t corrupted[MAX_FRAME];
        memcpy(corrupted, frame, flen);
        corrupted[i] ^= 0xA5;

        uint8_t out[MAX_DATA];
        if (frame_decode(corrupted, flen, out, sizeof out) != 0) {
            all_detected = 0;
            printf("  NOTE  byte %zu not detected (false-negative allowed by CRC probability)\n", i);
        }
    }
    /* A single-bit flip has a 1-in-2^32 chance of passing CRC by coincidence;
     * for a 22-byte frame all flips should be caught in practice. */
    CHECK(all_detected, "every single-byte corruption detected");
}

/* --- Trailing 0x00 present / absent ------------------------------- */
static void suite_delimiter(void)
{
    printf("\n[Trailing delimiter]\n");

    uint8_t data[15];
    fill_counter(data, sizeof data);

    uint8_t frame[MAX_FRAME];
    uint8_t out1[MAX_DATA], out2[MAX_DATA];

    size_t flen = frame_encode(data, sizeof data, frame, sizeof frame);

    /* With trailing 0x00 (full frame_encode output) */
    size_t n1 = frame_decode(frame, flen, out1, sizeof out1);
    CHECK(n1 == sizeof data && memcmp(data, out1, sizeof data) == 0,
          "decode WITH trailing 0x00");

    /* Without trailing 0x00 (pass flen-1) */
    size_t n2 = frame_decode(frame, flen - 1, out2, sizeof out2);
    CHECK(n2 == sizeof data && memcmp(data, out2, sizeof data) == 0,
          "decode WITHOUT trailing 0x00");
}

/* ------------------------------------------------------------------ main */
int main(void)
{
    printf("=== frame_codec test suite ===\n");

    suite_roundtrip();
    suite_no_zero_inside();
    suite_errors();
    suite_corrupted();
    suite_delimiter();

    printf("\n=== %d / %d passed ===\n", s_passed, s_run);
    return (s_passed == s_run) ? 0 : 1;
}
