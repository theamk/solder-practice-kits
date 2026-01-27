#include <fw_hal.h>

/*
Hardware connection:
  P3.0 - + and - buttons (via diodes)
  P3.1-P3.7 - ROW outputs
  P1.0 - SEL button input (to GND)
  P1.1, P1.6, P1.7, P5.4, P5.5 - COL outputs
*/

uint8_t active_col = 0;

#define NUM_LETTERS   6
uint8_t digit[5 * NUM_LETTERS] = {
  0b1111111,
  0b0001000,
  0b0001000,
  0b0001000,
  0b1111111,

  0b1111111,
  0b1001001,
  0b1001001,
  0b1001001,
  0b1001001,

  0b1111111,
  0b1000000,
  0b1000000,
  0b1000000,
  0b1000000,

  0b1111111,
  0b1000000,
  0b1000000,
  0b1000000,
  0b1000000,

  0b0111110,
  0b1000001,
  0b1000001,
  0b1000001,
  0b0111110,

  0, 0, 0, 0, 0
};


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


uint16_t isteps = 0;
uint8_t letter_idx = 0;

INTERRUPT(Timer0_Routine, EXTI_VectTimer0) {
  // Set LED (we can show only 1 at a time, so use fixed schedule)
  if (++active_col >= 5) { active_col = 0; }

  if (++isteps > 500) {
    isteps = 0;
    if (++letter_idx >= NUM_LETTERS) { letter_idx = 0; };
  };

  // a small pause between letters, so we can distiguish duplicate ones
  uint8_t rows = (isteps < 50) ? 0 : digit[active_col + letter_idx * 5];
  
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


void main(void) {
  hw_init();

  while (1) {
  }
}
