LED letter badge

# Assemlling and part list

### LED matrix 5x7, with 1.9mm pixel (pretty small)

Either common anode or common cathode can work, based on software
- Pretty hard to source, I found 1 source on Aliexpress:
  ["10PCS x 1.9MM 5X7 White Blue White Red Common Cathode/Anode LED Dot Matrix Digital Tube Module 757AS 757BS LED Display Module"]([https://www.aliexpress.us/item/2251801143009542.html)
   - Sold by [KESUN KESUN](https://www.aliexpress.com/store/1100399907)
   - 2025-12 Price was $8.26(red), $11.02 (yellow), $10.83 (green) + shipping
     I paid $30.38 for 20x (Yellow Anode 757BY + Green Cathode 757AG)
- Other option is https://www.aliexpress.us/item/3256807420112720.html - same description, very similar price.
  I suspect it's the same store.

### STC8G1K17-38I-DIP16

In 2025-12, bought 5x for $4.00 (free "choice" shipping), but the listing is already gone:
- [STC8G1K17 STC8G1K17-38I DIP16 STC 8G1K17-38I Single Chip Microcontroller IC Controller Chip STC8G1K17-38I-DIP16 Original](https://www.aliexpress.us/item/3256807299744981.html)
- there is new one even cheaper (5x for $3.75)

### Mechanicals

- 3x buttons (Tactile Switch 3.5x6 2-pin DIP)
   - 2025-12 [example](https://www.aliexpress.us/item/3256801442870232.html?), $2.14/50x, free ship
- 1x slide switch (SS12D00 or equivalent, 3 pins @ 2.5mm/2.54mm spacing)
- Power:
   - For CR2032, "shell" holder (BS-2032A but not all listing say this, look for 20mm inter-pin distance)
   - For 3xAAA, PH2.0 connector + 3xAAA battery box with switch and PH2.0 connector

### Misc parts

- 1x DIP-16 socket
- 7x 1.8W resistors... 220 ohm to save battery, but can do as low as 100 ohm if want brighter.
- 1x 0.1u capacitor (disc, with 2.54mm pin spacing)
- 2x small diodes (any will work, as long as they fit in the hole)

### Programming

You need to program STC8 chips. They accept regular serial TTL data, so you can get away with generic usb-serial.
The chip listens to instructions for first few mS after power-on, so you'll need a way to temproary disconnect
GND.

For advanced usage, you can get 4-pin 2.54mm clip and have auto-power-off circuit.

# Operation manual

Device starts in "display" mode. In display mode:
- `+++`  to select scroll/blink mode
- `---`  to choose speed
- `SEL`  to enter "message edit" mode
- Scroll/speed settings are permanently saved a few seconds after last edit

In message edit mode, you start with editing first character. Controls:
- `+++`  to increment current character
- `---`  to decrement current character
- `SEL`  to select next character
- long-press `SEL` to exit message edit mode, and save any changes
     - Alternetively, press `SEL` enough time to get to the last character
- There is a space character at the end of the message. Edit it to make message longer.
- Conversely, make last character into a space to make message shorter
- Data is saved when you exit edit mode. If you turn device off instead, all changes will be gone.

## Messages

Sometimes device shows a message pattern on the screen
```
   SAVED   EMPTY   CORRUPT EFAIL   WFAIL
    77      03      05      41      42
   .ooo.   .ooo.   .ooo.   .ooo.   .....
   .ooo.   .ooo.   .....   .....   .ooo.
   .ooo.   .....   .ooo.   .....   .....
   .....   .....   .....   .....   .....
   .ooo.   .....   .....   .....   .....
   .ooo.   .....   .....   .....   .....
   .ooo.   .....   .....   .ooo.   .ooo.
```

- `SAVED` - saved settings to EEPROM (permanent storage)
- `EMPTY` - EEPROM empty (device was just assembled)
- `CORRUPT` - EEPROM has invalid data (powered off while writing?)
- `EFAIL`/`WFAIL` - EEPROM failed to erase/write (low battery? chip has worn out?)


# Testing/orders

### Revision 1

Ordered from JLCPCB 2025-12-27
- 5x, green color, "Lead-free HASL", everything else default
- Cost:
   - Merchandise Total:  $3.10
   - Shipping Estimate:  $3.12  (was $7.28, but got some coupon)
   - Sales Tax:          $0.39
   - Grand Total:        $6.61

Notes:
- Assembled with 220 ohm resitors
- Diodes are backwards - they pull P30 up, but chip has no pull-downs...
- Board is assymetric, we should center the chip
- Need to check if we really need 7 resistors.. Can we do with 5? How much worse will brightness be?
- The power switch shorting Vcc an GND is a cute trick.. if there were any filter caps on-board.
  But it also makes it impossible to in-circut reprogram the device when battery is installed.
- Now that I plan to program device with on-board buttons, why did I bother with programming connector at all?
- +/- buttons is connected to RxD pin.. so when programmer is hooked up, it is driving those high hard,
  making those buttons not work.

### Revision 1.1

- Removed power switch sorting to GND
- Reversed diodes
- Removed programming header, centered the chip
- Aligned switch and SEL button, moved many connections to back layer
- Moved battery connector even higher
- Decided to keep 7 resistors to keep firmware simpler, plus those are easy to solder
- Decided to keep button on RxD, as other pins are even worse (and I should make a better programmer)

Ordered:
- 30x, black color, "Lead-free HASL", everything else default
- Cost:
   - Merchandise Total:  $11.70
   - Shipping Charge:    $6.45   (pro-rated, had 2nd order)
   - Sales Tax:          $1.14   (pro-rated)
   - Grand Total:        $19.28  ($0.64 ea, pro-rated)

Notes:
- For next revision, need to indicate where pin 1 is (LED module's label should be on the left)
