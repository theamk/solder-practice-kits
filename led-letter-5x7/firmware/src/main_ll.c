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

  P1M1 = 0x01; P1M0 = 0xFE;  // P1.0 is Hi-Z input, rest are push-pull outputs
  P3M1 = 0x01; P3M0 = 0xFE;  // P3.0 is Hi-Z input, rest are push-pull outputs
  P5M1 = 0x00; P5M0 = 0xFF;  // P5 is all outputs
  P1 = P1_BASE; P3 = P3_BASE; P5 = P5_BASE;
  P1PU = (1<<0); // P1.0 (sel button) has 4.7K pullup
  P3PU = (1<<0); // P3.0 (+/- buttons) has 4.7K pullup

  // High drive current on all ports
  P0DR = 0xFE; P3DR = 0xFE; P5DR = 0xFF;

  TMOD = 0; // T0 is in timer mode 0 (16 bit auto-reload)
  AUXR |= (1<<6)|(1<<7); // T0x12=1, T0x12=1 -> clock source is SYSClk/1
  ET0 = 1; // interrupts enabled on both
  uint16_t val = 65536 - __CONF_FOSC/TIMER0_HZ;
  TH0 = val >> 8; TL0 = val & 0xFF;
  TR0 = 1; // timer 0 on

  EA = 1; // enable interrupts
}

uint8_t active_col = 0;

// Turn off display, and select the active column from active_col global
// active_col==0 is left column, active_col==5 is right column
inline static void hw_select_display_column() {
  // Columns off
  P1 = P1_BASE; P5 = P5_BASE;
  // Rows off
  P3 = P3_BASE;
  // Set column
  switch (active_col) {
  case 0: P11 = (~COL_IDLE) & 1; break;
  case 1: P16 = (~COL_IDLE) & 1; break;
  case 2: P17 = (~COL_IDLE) & 1; break;
  case 3: P54 = (~COL_IDLE) & 1; break;
  default: P55 = (~COL_IDLE) & 1; break;
  }
}

// Turn on pixels in selected colimn (set by hw_select_display_column)
// Rows are bits: LSB(0x01) is top row, bit 7 (0x40) is bottom row
inline static void hw_enable_display_rows(uint8_t rows) {
  P3 = P3_BASE ^ (rows << 1);
}

// Persistent settings
uint8_t scroll_mode = 1;

#define MAX_MESSAGE_SPEED  2
uint8_t message_speed = 1;

// indices into "font" array, null-terminated
#define MAX_MESSAGE_LEN    16
char message[MAX_MESSAGE_LEN] = {'H' - 64, 'E' - 64, 'L' - 64, 'L' - 64, 'O' - 64, 0};

// Interrupt handler state
uint16_t isteps = 1;
uint8_t letter_idx = 0;
uint8_t letter_shift = 0;

uint8_t plus_debounce = 0;
uint8_t minus_debounce = 0;
uint8_t sel_debounce = 0;

// Shared state between main loop
volatile uint8_t plus_press = 0;
volatile uint8_t minus_press = 0;
volatile uint8_t sel_press = 0; // 1 = press, 2 = long press

volatile uint8_t edit_mode = 0xff; // if != 0xff, we are in edit mode, value=index to edit



INTERRUPT(Timer0_Routine, EXTI_VectTimer0) {
   // Scroll/advance letter
  if (!--isteps) {
    if (++letter_shift >= 6) {
      // Letter done, next one
      letter_shift = 0;
      // We include null terminator as well, to serve as a space
      if (!message[letter_idx++]) { letter_idx = 0; };
    }
    if (edit_mode == 0xff) {
      isteps = (message_speed == 0) ? 500 : (message_speed == 1) ? 300 : 100;
    } else {
      isteps = 100;
    }
  }

  // Output selected row to LED (we can show only 1 at a time, so use a fixed schedule)
  if (++active_col >= 5) { active_col = 0; }
  uint8_t rows;
  if (edit_mode != 0xff) {
    uint8_t c = message[edit_mode];
    // blink letters to show we are editing, except for space which we alternate with underscore
    // TODO: add special "enf of message" symbol, and a separate space
    rows = (letter_shift % 2) ? font_5x7[active_col + c * 5] : (c == 0) ? 0x40 : 0;
  } else if (!scroll_mode) {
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


  // Select next column, and turn off lights so they don't interfere with buttons
  hw_select_display_column();

  // Handle +/- buttons (based on active_col)
  // The button commons are connected to active_col=1 and active_col=2, and we need to
  // swap them depending on polarity
  switch (active_col) {
  case 1 + (COL_IDLE & 1): // Plus
    if (P30) {
      plus_debounce = 0;
    } else if (++plus_debounce == 2) {
      plus_press = 1;
    } else if (plus_debounce == 100) {
      plus_press = 2; // auto-repeat engaged
      plus_debounce = 90;
    }; break;
  case 2 - (COL_IDLE & 1): // Minus
    if (P30) {
      minus_debounce = 0;
    } else if (++minus_debounce == 2) {
      minus_press = 1;
    } else if (minus_debounce == 100) {
      minus_press = 2; // auto-repeat engaged
      minus_debounce = 90;
    }; break;
  case 0: // Sel
    // don't have to check "col" for "sel" button, but let's do anyway to keep debounce timing constant
    if (P10) {
      sel_debounce = 0;
    } else if (++sel_debounce == 2) {
      sel_press = 1;
    } else if (sel_debounce == 200) {
      sel_press = 2; // long-press engaged
    } else if (sel_debounce > 200) {
      sel_debounce = 250; // do not autorepeat
    }; break;
  }

  // Turn them back on.
  hw_enable_display_rows(rows);
}


void main(void) {
  hw_init();

  while (1) {
    // Interrupt takes care of lights and button debounce
    if (edit_mode == 0xff) { // Regular display mode
      if (plus_press) {
        plus_press = 0;
        scroll_mode = !scroll_mode;
        letter_idx = 0;
        letter_shift = 0;
      }
      if (minus_press) {
        minus_press = 0;
        if (++message_speed > MAX_MESSAGE_SPEED) { message_speed = 0; }
      }
      if (sel_press) {
        sel_press = 0;
        edit_mode = 0; // Enter edit mode
      }
    } else {  // edit mode
      if (plus_press) {
        plus_press = 0;
        if (message[edit_mode] == 0) {
          // starting new character, ensure we still have terminator
          message[edit_mode + 1] = 0;
        }
        if (++message[edit_mode] >= font_5x7_size) {
          // Don't allow zero value except at the end of string
          message[edit_mode] = (message[edit_mode + 1] == 0) ? 0 : 1;
        }
      }

      if (minus_press) {
        minus_press = 0;
        if (message[edit_mode] == 0) {
          // starting new character, ensure we still have terminator
          message[edit_mode + 1] = 0;
        }
        if ((message[edit_mode] == 0) ||
            ((message[edit_mode] == 1) && (message[edit_mode + 1] != 0))) {
          // Don't allow zero value except at the end of string
          message[edit_mode] = font_5x7_size - 1;
        } else {
          message[edit_mode]--;
        }
      }

      if (sel_press) {
        if ((edit_mode >= (sizeof(message) - 2)) || (!message[edit_mode]) || (sel_press == 2)) {
          // Either we passed end of message, or run out of space, or did a long press. Exit edit_mode.
          // TODO: save eeprom if needed
          edit_mode = 0xff;
          letter_idx = 0;
          letter_shift = 0;
        } else {
          edit_mode++; // next character
        }
        sel_press = 0;
      }
    }; // end of edit/regular display mode switch

  } // end if while(1)
}
