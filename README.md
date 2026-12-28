# ESP32-S3 Capacitance Meter

A USB-powered meter for loose capacitors. A 74HC14 repeatedly charges and discharges the capacitor. The ESP32-S3 times each cycle and displays the capacitance and frequency.

The two ranges target **10 pF to 1,000 µF**. At the low end, even moving the test leads can change the reading.

[Arduino sketch](CapacitanceMeter/CapacitanceMeter.ino) · [Schematic (SVG)](hardware/CapacitorTool.svg) · [Schematic (PNG)](hardware/CapacitorTool.png)

## Parts

| Reference | Part |
| --- | --- |
| A1 | ESP32-S3 N16R8 development board |
| DS1 | 1.9″ ST7789 SPI display, 320 × 170 |
| U1 | 74HC14 Schmitt-trigger inverter, DIP-14 |
| R1, R2, R3 | 330 kΩ, 1 kΩ, 100 Ω respectively |
| C1, C2 | 100 nF ceramic, 47 pF C0G/NP0 |
| SW1 | Six-pin DPDT ON–OFF–ON switch, three fixed positions |
| SW2 | Normally open pushbutton |
| J1 | Two test clips or a two-pin socket |

## Wiring

![ESP32-S3, display, range switch and 74HC14 timing circuit](hardware/CapacitorTool.png)

Connect **VCC and BLK to 3V3** on this display. Keep the leads from J1 to U1 short. Check the switch contacts with a multimeter before wiring them.

| SW1 position | Closed contacts | Use |
| --- | --- | --- |
| Small (center) | None | Up to about 100 nF |
| Large | 1–2 and 4–5 | About 100 nF and up |
| Discharge | 2–3 and 5–6 | Drain the test charge after measuring |

## Upload

1. Download and unzip the repository. Open `CapacitanceMeter/CapacitanceMeter.ino` in Arduino IDE.
2. In Boards Manager, install **esp32 by Espressif Systems** (tested with 3.3.12). No extra libraries are needed.
3. Select **ESP32S3 Dev Module**, **16 MB flash**, **16M Flash (3MB APP/9.9MB FATFS)**, **OPI PSRAM**, **Hardware CDC and JTAG**, and **USB CDC On Boot → Enabled**.
4. Connect the board’s native USB port, upload, then open Serial Monitor at **115200 baud** with **Newline** selected. Send `?` to check the switch position and calibration.

## Calibrate

**J1 has no input protection.** Discharge each capacitor and verify 0 V before connecting it. For polarized parts, connect positive to J1.1.

Wait for the frequency to settle before sending each command. Use measured reference values if available.

| Range | Connect to J1 | Action |
| --- | --- | --- |
| Small | Nothing | Press and release SW2. Keep C2 fitted and wait for `EMPTY`. |
| Small | 1 nF | Send `s 1000` (pF) |
| Large | 100 nF | Send `a 100` (nF) |
| Large | 1 µF | Send `b 1000` (nF) |

Use Discharge between parts. The seven-second countdown doesn't measure voltage. Keep power on between `a` and `b`.

## Measure

Connect a capacitor and the reading updates automatically. Follow `USE SMALL` or `USE LARGE` to change ranges. `CAL` means the selected range is calibrated. `ESTIMATE` means it still needs a reference.

The ESP32 saves calibration across power cycles. Zero again if you change the test leads. Send `reset` to clear both ranges.

If you see `NO PULSES` with J1 empty in Small, check the connection from U1 pin 4 through R3 to GPIO7.
