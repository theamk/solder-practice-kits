LED letter badge

# Assemlling and part list

### LED matrix 5x7, with 3mm pixel (biggish)

Either common anode or common cathode can work, based on software
- Pretty hard to source, I got some on Aliexpress by accident:
  [10PCS F1.9mm 5x7 Dot Matrix Digital Tube Luminous Module LED Digital Display Luminous Screen](https://www.aliexpress.us/item/3256809216705601.html)
   - Sold by [LXLX Store](https://www.aliexpress.com/store/1102372500)
   - I paid $12.18 for 10x (red) in 2026-02
   - I was shipped "12057BS" displays. I assume accidentally

### Other parts

See [../led-letter-5x7] for descriptions

- STC8G1K17-38I-DIP16
- 3x buttons (Tactile Switch 3.5x6 2-pin DIP)
- 1x slide switch (SS12D00 or equivalent, 3 pins @ 2.5mm/2.54mm spacing)
- Power:
   - For CR2032, "shell" holder (BS-2032A but not all listing say this, look for 20mm inter-pin distance)
   - For 3xAAA, PH2.0 connector + 3xAAA battery box with switch and PH2.0 connector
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

See [../led-letter-5x7]

# Testing/orders

### Revision 1.1

Cloned led-letter-5x7
Created new part for larger screen, and updated layout for it
