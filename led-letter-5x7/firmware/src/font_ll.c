#include <fw_hal.h>

// 5x7 Font.
// For efficiency, we want to store it as 5 chars, 7 bits. For ease of writing, we want each row to be horizontal.
// Our solution? Huge macro.

#define BSEL(x, r1, r2, r3, r4, r5, r6, r7) (         \
  (((r7 >> x) & 1) << 6) | \
  (((r6 >> x) & 1) << 5) | \
  (((r5 >> x) & 1) << 4) | \
  (((r4 >> x) & 1) << 3) | \
  (((r3 >> x) & 1) << 2) | \
  (((r2 >> x) & 1) << 1) | \
  (((r1 >> x) & 1) << 0) )

#define C(code, r1, r2, r3, r4, r5, r6, r7)                \
  BSEL(4, r1, r2, r3, r4, r5, r6, r7), \
  BSEL(3, r1, r2, r3, r4, r5, r6, r7), \
  BSEL(2, r1, r2, r3, r4, r5, r6, r7), \
  BSEL(1, r1, r2, r3, r4, r5, r6, r7), \
  BSEL(0, r1, r2, r3, r4, r5, r6, r7)

__CODE const uint8_t font_ll[] = {
  C(' ', 0, 0, 0, 0, 0, 0, 0), // entry 0 is EOF, and must be all-zeros
  C('H',
    0b10001,
    0b10001,
    0b10001,
    0b11111,
    0b10001,
    0b10001,
    0b10001),
  C('E',
    0b11111,
    0b10000,
    0b10000,
    0b11111,
    0b10000,
    0b10000,
    0b11111),
  C('L',
    0b10000,
    0b10000,
    0b10000,
    0b10000,
    0b10000,
    0b10000,
    0b11111),
  C('O',
    0b11111,
    0b10001,
    0b10001,
    0b10001,
    0b10001,
    0b10001,
    0b11111),

  C(0, 0, 0, 0, 0, 0, 0, 0)
};

__CODE const uint8_t font_ll_size = sizeof(font_ll) / 5;
