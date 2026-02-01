#include <fw_hal.h>

#include <stddef.h>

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

  // Set up timer
  TMOD = 0; // T0 is in timer mode 0 (16 bit auto-reload)
  AUXR |= (1<<6)|(1<<7); // T0x12=1, T0x12=1 -> clock source is SYSClk/1
  ET0 = 1; // interrupts enabled on both
  uint16_t val = 65536 - __CONF_FOSC/TIMER0_HZ;
  TH0 = val >> 8; TL0 = val & 0xFF;
  TR0 = 1; // timer 0 on

  // Configure EEPROM speed
  IAP_SetWaitTime();
  IAP_SetEnabled(HAL_State_ON);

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


#define NUM_MESSAGE_SPEED  5
__CODE const uint16_t reload_values[NUM_MESSAGE_SPEED] =
  {700, 500, 300, 100, 70};

// end-of-text marker
__CODE const uint8_t eot_marker[5] = {
  0b0000000,
  0b0001000,
  0b0010100,
  0b0001000,
  0b0000000
};

// Persistent settings
typedef struct settings_struct {
  uint8_t scroll_mode;
  uint8_t message_speed;

  uint16_t reserved;

// indices into "font" array, right-padded with 0xff value
#define MAX_MESSAGE_LEN    32
  char message[MAX_MESSAGE_LEN];

#define TRAILER_VAL        0x27CD
  uint16_t trailer;
} settings_t;

settings_t s = {
  1, // scroll mode
  2, // message_speed
  0, // reserved
  {'H' - 64, 'E' - 64, 'L' - 64, 'L' - 64, 'O' - 64, 0},
  TRAILER_VAL // trailer
};

// Derived state: length of s.message, number of characters
// Invariant: message_len >= 1
// Invariant: s.message[message_len] == 0xff, s.message[message_len - 1] != 0xff
uint8_t message_len = 0;

// Interrupt handler state
uint16_t isteps = 1;
uint8_t letter_idx = 0;
uint8_t letter_shift = 0;

uint8_t dc_counter = 0;

uint8_t plus_debounce = 0;
uint8_t minus_debounce = 0;
uint8_t sel_debounce = 0;

// Shared state between main loop
volatile uint8_t plus_press = 0;
volatile uint8_t minus_press = 0;
volatile uint8_t sel_press = 0; // 1 = press, 2 = long press
volatile uint8_t dc_passed = 0; // decasecond (0.1s) has passed

volatile uint8_t edit_mode = 0xff; // if != 0xff, we are in edit mode, value=index to edit
volatile uint8_t msg_mode = 0; // if no-zero, "message" is shown
#define PAUSE_BLINK_AFTER_CHANGE  10
volatile uint8_t pause_blink = 0;

// Restart display from scratch
void restart_display_state() {
  EA = 0; // disable interrupts
  isteps = reload_values[s.message_speed];
  letter_idx = 0;
  letter_shift = 0;
  pause_blink = 0;
  EA = 1; // enabled them back
}


INTERRUPT(Timer0_Routine, EXTI_VectTimer0) {
  // Decasecond counter
  if (++dc_counter == (TIMER0_HZ / 10)) {
    dc_counter = 0;
    dc_passed++;
  }

  // Scroll/advance letter
  if (!--isteps) {
    if (++letter_shift >= 6) {
      // Letter done, next one
      // We include one extra character to serve as a space
      if (++letter_idx > message_len) { letter_idx = 0; };
      letter_shift = 0;
    }
    if (edit_mode == 0xff) {
      isteps = reload_values[s.message_speed];
    } else {
      isteps = 100;
    }
    if (pause_blink) { pause_blink--; };
  }

  // Output selected row to LED (we can show only 1 at a time, so use a fixed schedule)
  if (++active_col >= 5) { active_col = 0; }
  uint8_t rows;
  if (msg_mode != 0) {
    rows = (active_col >= 1 && active_col <= 3) ? msg_mode : 0;
  } else if (edit_mode != 0xff) {
    uint8_t c = s.message[edit_mode];
    // blink letters to show we are editing, except for space which we alternate with underscore
    // if we are beyond end-of-text
    rows = (((letter_shift % 2) == 0) && !pause_blink) ? 0 :
      (edit_mode >= message_len) ? eot_marker[active_col] :
      (c == 0) ? 0x40 : font_5x7[active_col + c * 5];
  } else if (!s.scroll_mode) {
    uint8_t c = (letter_idx >= message_len) ? 0 : s.message[letter_idx];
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
      uint8_t c = letter_idx ? s.message[letter_idx - 1] : 0;
      rows = font_5x7[c * 5 + a_idx];
    } else if (a_idx == 5) {   // blank between letters
      rows = 0;
    } else {  // Current character
      uint8_t c = (letter_idx >= message_len) ? 0 : s.message[letter_idx];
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
    } else if (plus_debounce == 150) {
      plus_press = 2; // auto-repeat engaged
      plus_debounce = 120;
    }; break;
  case 2 - (COL_IDLE & 1): // Minus
    if (P30) {
      minus_debounce = 0;
    } else if (++minus_debounce == 2) {
      minus_press = 1;
    } else if (minus_debounce == 150) {
      minus_press = 2; // auto-repeat engaged
      minus_debounce = 120;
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

void update_message_len_and_trim() {
  uint8_t i = (MAX_MESSAGE_LEN - 1);
  // Truncate eot characters (0xff)
  while (i && (s.message[i] == 0xFF)) { i--; };
  // Trim spaces
  while (i && (s.message[i] == 0x00)) { s.message[i] = 0xff; i--; };
  message_len = i + 1;
}

void settings_load() {
  // We could read via direct memory access, but that'd require putting MCU type
  // into firmware. Since we only do it once, we'll use IAP block instead.

  // Read trailer first, if it's not present, don't load
  uint16_t trailer_pos = offsetof(struct settings_struct, trailer);
  IAP_CmdRead(trailer_pos);
  uint16_t val = IAP_ReadData();
  IAP_CmdRead(trailer_pos + 1);
  val |= IAP_ReadData() << 8;

  if (val != TRAILER_VAL) {
    // indicate load failed, keep existing settings
    IAP_CmdRead(0); // check byte 0 to see if it's empty or corrupt
    msg_mode = (IAP_ReadData() == 0xff) ? 0x03 : 0x05;
    SYS_Delay(500);
    msg_mode = 0;
  } else {
    // Load OK, read from EEPROM
    for (uint16_t i=0; i<sizeof(settings_t); i++) {
      IAP_CmdRead(i);
      ((uint8_t*)(&s))[i] = IAP_ReadData();
    }
  }
  update_message_len_and_trim();
  // Validate / fix up the settings, in case of a bug or a firmware update
  if (s.message_speed >= NUM_MESSAGE_SPEED) {
    s.message_speed = 1;
  };
  for (uint8_t i=0; i<message_len; i++) {
    if (s.message[i] >= font_5x7_size) {
      s.message[i] = 1;
    }
  }
}

void settings_save() {
  s.trailer = TRAILER_VAL; // just in case

  uint16_t i;
  // Pad message with 0xFF before saving
  for (i=(message_len + 1); i<MAX_MESSAGE_LEN; i++) {
    s.message[i] = 0xFF;
  }

  // Idea: track "erase" vs "write" separately
  uint8_t need_change = 0;
  for (i=0; i<sizeof(settings_t); i++) {
    IAP_CmdRead(i);
    if (((uint8_t*)(&s))[i] != IAP_ReadData()) {
      need_change = 1;
    }
  }

  if (!need_change) { return; }

  IAP_CmdErase(0);
  if (IAP_IsCmdFailed()) {
    IAP_ClearCmdFailFlag();
    msg_mode = 0x41; // erase failed
    SYS_Delay(500);
    msg_mode = 0;
    return;
  }

  for (i=0; i<sizeof(settings_t); i++) {
    IAP_WriteData(((uint8_t*)(&s))[i]);
    IAP_CmdWrite(i);
    if (IAP_IsCmdFailed()) {
      IAP_ClearCmdFailFlag();
      msg_mode = 0x42; // write failed
      SYS_Delay(500);
      msg_mode = 0;
      return;
    }
  }

  msg_mode = 0x77; // Save OK
  SYS_Delay(500);
  msg_mode = 0;
}


void main(void) {
  hw_init();
  settings_load();

  // How long to wait (in 0.1s units) with no button presses befor we record
  // settings.
#define AUTOWRITE_INTERVAL_DC    50
  static uint8_t write_timer = 0;
  static uint8_t just_erased_last = 0;

  while (1) {
    // Interrupt takes care of lights and button debounce

    if (dc_passed) { // 0.1 sec passed
      dc_passed = 0;
      if (write_timer) {
        if (!--write_timer) {
          settings_save();
        }
      }
    }

    if (edit_mode == 0xff) { // Regular display mode
      if (plus_press) {
        plus_press = 0;
        s.scroll_mode = !s.scroll_mode;
        write_timer = AUTOWRITE_INTERVAL_DC;
        restart_display_state();
      }
      if (minus_press) {
        minus_press = 0;
        if (++s.message_speed >= NUM_MESSAGE_SPEED) { s.message_speed = 0; }
        write_timer = AUTOWRITE_INTERVAL_DC;
      }
      if (sel_press) {
        sel_press = 0;
        restart_display_state();
        edit_mode = 0; // Enter edit mode
        just_erased_last = 0;
        write_timer = 0; // Cancel any auto-write timers
      }
    } else {  // edit mode

      uint8_t char_edited = 0;
      if (plus_press) {
        plus_press = 0;
        just_erased_last = 0;
        if (edit_mode == message_len) { // Start a new character
          s.message[edit_mode] = 0;
          message_len++;
        } else if (s.message[edit_mode] < (font_5x7_size - 1)) { // Regular increment
          s.message[edit_mode]++;
        } else if (edit_mode && (edit_mode == (message_len - 1))) { // Erase final character
          message_len--;
          s.message[edit_mode] = 0xff;
          just_erased_last = 1;
        } else { // Regular wrap to zero
          s.message[edit_mode] = 0;
        };
        char_edited = 1;
      }

      if (minus_press) {
        minus_press = 0;
        just_erased_last = 0;
        if (edit_mode == message_len) { // Start a new character
          s.message[edit_mode] = font_5x7_size - 1;
          message_len++;
        } else if (s.message[edit_mode] > 0) { // Regular decrement
          s.message[edit_mode]--;
        } else if (edit_mode && (edit_mode == (message_len - 1))) { // Erase final character
          message_len--;
          s.message[edit_mode] = 0xff;
          just_erased_last = 1;
        } else { // Regular wrap to max char
          s.message[edit_mode] = font_5x7_size - 1;
        }
        char_edited = 1;
      }

      if (char_edited) {
        restart_display_state();
        pause_blink = PAUSE_BLINK_AFTER_CHANGE;
      }

      if (sel_press) {
        if (just_erased_last && (edit_mode >= 1)) {
          // Special case: just erased last character. Instead of exiting, go back 1, so we erase next
          // if needed.
          edit_mode--;
        } else if ((edit_mode >= (sizeof(s.message) - 2)) || (edit_mode >= message_len) || (sel_press == 2)) {
          // Either we passed end of message, or run out of space, or did a long press. Exit edit_mode.
          update_message_len_and_trim();
          settings_save();
          edit_mode = 0xff;
        } else {
          edit_mode++; // next character
        }
        just_erased_last = 0;
        sel_press = 0;
        restart_display_state();
        pause_blink = PAUSE_BLINK_AFTER_CHANGE;
      }
    }; // end of edit/regular display mode switch

  } // end if while(1)
}
