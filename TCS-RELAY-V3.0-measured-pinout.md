# TCS+RELAY V3.0 — measured pinout

Relay board from Delphi DS150E / Autocom CDP+ dual-board interface.
Measured with a multimeter on 2026-12-28. No reliable public pinout was found,
so this is published to help anyone repairing or reusing the board.

Numbering: J1003 (18 pins, left) and J1004 (20 pins, right), top to bottom,
board viewed from the component side.

## Power and control

- J1003 pin 17 = GND, pin 18 = +5 V (next to the large capacitor)
- J1004 pin 20 = GND
- J1003 pins 13, 14, 15 = 4.88 V at rest (STM8 lines, not direct relay inputs)
- J001: 1 GND, 2 VDD (+5 V), 3 SWIM, 4 NRST. Hold the STM8 in reset with J001 pin 4 to GND.
- Relays are driven directly at the ULN2003A inputs, through the resistor
  networks next to each ULN, with +5 V through a 1 kΩ resistor.
  One energised relay draws about 28 mA at 5 V.
- There is no 74HC595 on this board.

## J1004 to OBD connector

| OBD | J1004 |
|---|---|
| 1 | 7 |
| 2 | 9 |
| 3 | 10 |
| 4 | 20 |
| 5 | 20 |
| 6 | 14 |
| 7 | 16 |
| 8 | 18 |
| 9 | not connected |
| 10 | 11 |
| 11 | 12 |
| 12 | 13 |
| 13 | 15 |
| 14 | 17 |
| 15 | 19 |
| 16 | 5 |

## Measured relay contacts

Only when commanded, unless stated otherwise.

U1000 (resistor column, top to bottom):
1. J1003-12 to J1004-9 (OBD2)
2. J1003-12 to J1004-17 (OBD14)
3. J1003-10 to J1004-18 (OBD8)
4. J1003-8 to J1004-18 (OBD8)
5. J1003-6 to J1004-18 (OBD8)
6. J1003-4 to J1004-18 (OBD8)
7. J1003-2 to J1004-18 (OBD8)

U1001 (resistor row below the ULN, left to right):
1. J1003-11 to J1004-2
2. J1003-11 to J1004-17 (OBD14)
3. J1003-11 to J1004-9 (OBD2)
4. contact not found (relay clicks)
5. J1003-11 to J1004-14 (OBD6)
6. contact not found (relay clicks)
7. changeover, common J1003-12: rest J1004-18 (OBD8), commanded J1004-14 (OBD6)

U1002 (resistor column, top to bottom; the 8th component is a capacitor):
1. changeover, common J1003-11: rest J1004-18 (OBD8), commanded J1004-16 (OBD7)
4. J1003-12 to J1004-16 (OBD7)
Resistors 2, 3, 5, 6, 7 had no effect in this test.

Direct links: J1003-11 to J1004-18 and J1003-12 to J1004-18 (OBD8),
opened when the changeover relays above are commanded.

Verify with a multimeter before applying power. Own measurements, no warranty.
