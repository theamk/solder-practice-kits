#include <fw_hal.h>

/*
Hardware connection:
  P3.0 - + and - buttons (via diodes)
  P3.1-P3.7 - ROW outputs
  P1.0 - SEL button input (to GND)
  P1.1, P1.6, P1.7, P5.4, P5.5 - COL outputs
*/

// characters from font_5x7.c
extern __CODE const uint8_t font_5x7[];
extern __CODE const uint8_t font_5x7_size;

// Uncomment line below when COL outputs are anodes (positive), LDM-575AX variant
//#define COL_ANODE

#ifdef COL_ANODE
#define COL_IDLE   0x00
#else
#define COL_IDLE   0x7F
#endif

#define P3_BASE   (0x01 | ((0xFF ^ COL_IDLE) << 1))
#define P1_BASE   (0x01 | (0xFF & (COL_IDLE << 1)))
#define P5_BASE   (COL_IDLE)

#define TIMER0_HZ   1000


void hw_init() {
  SFRX_ON(); // Set P_SW2.EXFR, enabling access to special function register (XFR)
  // On devices with <64KB if RAM, this has no downside, but SDK often turns it off for some reason

  P1M1 = 0; P1M0 = 0xFF ^ (1<<0);  // P10 is QBD input, rest are push-pull outputs
  P3M1 = 0; P3M0 = 0xFF ^ (1<<0);  // P30 is QBD input, rest are push-pull outputs
  P5M1 = 0; P5M0 = 0xFF;       // P5 is all outputs
  P1 = P1_BASE; P3 = P3_BASE; P5 = P5_BASE;

  TMOD = 0; // T0 is in timer mode 0 (16 bit auto-reload)
  AUXR |= (1<<6)|(1<<7); // T0x12=1, T0x12=1 -> clock source is SYSClk/1
  ET0 = 1; // interrupts enabled on both
  uint16_t val = 65536 - __CONF_FOSC/TIMER0_HZ;
  TH0 = val >> 8; TL0 = val & 0xFF;
  TR0 = 1; // timer 0 on

  EA = 1; // enable interrupts
}

uint8_t active_col = 0;

// Set display to current row matrix, column comes from active_col global
// Rows are bits: LSB(0x01) is top row, bit 7 (0x40) is bottom row
// Columns are scanned: active_col==0 is left column, active_col==5 is right column
inline static void hw_set_display_value(uint8_t rows) {
  // Columns off
  P1 = P1_BASE; P5 = P5_BASE;
  // Set value
  P3 = P3_BASE ^ (rows << 1);
  // Set column
  switch (active_col) {
  case 0: P11 = (~COL_IDLE) & 1; break;
  case 1: P16 = (~COL_IDLE) & 1; break;
  case 2: P17 = (~COL_IDLE) & 1; break;
  case 3: P54 = (~COL_IDLE) & 1; break;
  default: P55 = (~COL_IDLE) & 1; break;
  }
}


// Persistent settings
uint8_t scroll_mode = 1;
// indices into "font" array, null-terminated
char message[] = {1, 2, 3, 4, 5, 6, 7, 0};

// Interrupt handler state
uint16_t isteps = 0;
uint8_t letter_idx = 0;
uint8_t letter_shift = 0;


INTERRUPT(Timer0_Routine, EXTI_VectTimer0) {
  // Set LED (we can show only 1 at a time, so use fixed schedule)
  if (++active_col >= 5) { active_col = 0; }

  // Advance letter
  if (++isteps > 200) {
    if (++letter_shift >= 6) {
      // Letter done, next one
      letter_shift = 0;
      // We include null terminator as well, to serve as a space
      if (!message[letter_idx++]) { letter_idx = 0; };
    }
    isteps = 0;
  }

  uint8_t rows;

  if (!scroll_mode) {
    uint8_t c = message[letter_idx];
    // a small pause between letters, so we can distiguish duplicate ones
    rows = (letter_shift == 0) ? 0 : font_5x7[active_col + c * 5];
  } else {
    // scroll letter continously
    // shift  *0 *1 *2 *3 *4 <-- active_col
    //   0    A0 A1 A2 A3 A4
    //   1    A1 A2 A3 A4 --
    //   2    A2 A3 A4 -- B0
    //   3    A3 A4 -- B0 B1
    //   4    A4 -- B0 B1 B2
    //   5    -- B0 B1 B2 B3
    uint8_t a_idx = active_col + letter_shift;
    if (a_idx <= 4) {         // Previous character
      uint8_t c = letter_idx ? message[letter_idx - 1] : 0;
      rows = font_5x7[c * 5 + a_idx];
    } else if (a_idx == 5) {   // blank between letters
      rows = 0;
    } else {  // Current character
      uint8_t c = message[letter_idx];
      rows = font_5x7[c * 5 + a_idx - 6];
    }
  }

  hw_set_display_value(rows);
}


void main(void) {
  hw_init();

  while (1) {
  }
}
