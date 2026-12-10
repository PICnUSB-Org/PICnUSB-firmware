# I²C LCD

The `lcd-i2c` example turns on the backlight of a 5 V Surenoo SLC1602Q 16×2 display
with a PCF8574T I²C expander and accepts row commands over USB serial. The
PIC16F1455 uses its MSSP peripheral at 100 kHz to drive the
AIP31066 (HD44780-compatible) controller in 4-bit mode. [Surenoo SLC1602Q module](https://www.surenoo.com/products/7957705) · [AliExpress listing](https://pl.aliexpress.com/item/1005004019013572.html)

## Wire the display

With power off, set the PICnUSB voltage selector **J4 to pins 1–2 (5 V)**.
Use the 5 V-rated PIC16F1455 board and the LCD's four-pin **CN1 or CN2**
connector. Locate J5 pin 1 by the square pad. Pins 4, 6, 8 and 10
are consecutive positions in the even-numbered column. [PICnUSB board schematic](https://github.com/PICnUSB-Org/PICnUSB-hardware/blob/main/electronics/exports/schematic.pdf)

| LCD CN1 or CN2 | PICnUSB J5 | Signal |
| ---     | ---             | --- |
| 1 · VSS | 6 · GND         | Ground |
| 2 · VDD | 4 · VMCU        | 5 V with J4 set to 5 V |
| 3 · SDA | 10 · PGEC / RC1 | I²C data |
| 4 · SCL | 8 · PGED / RC0  | I²C clock |

Use one pull-up on each bus line to VMCU. If the LCD already has SDA and SCL
pull-ups, use those. Otherwise add a 4.7 kΩ resistor from SDA to VMCU and
another from SCL to VMCU. Leave CN3, the LCD's parallel header, open. PICnUSB
can power the display from USB through J5. With USB power applied, check for
approximately 5 V between J5 pins 4 and 6.

## Build and run

Select **PICnUSB / lcd-i2c** in MPLAB for VS Code and run **MPLAB CMake: Build
(Production)**, or run the following from the firmware root with the
[project tools installed](../../README.md#build-from-the-command-line).

```sh
mplab project build .vscode/PICnUSB.mplab.json --configuration lcd-i2c
```

The build produces `out/PICnUSB/lcd-i2c.hex` and `out/PICnUSB/lcd-i2c.elf`.
Disconnect the LCD during ICSP programming because SDA and SCL share the
programmer's PGEC and PGED pins. After programming, power off, disconnect the
programmer, connect the LCD, and reapply USB power. The backlight comes on
and the display shows the following startup text.

```text
|MaxEELabs       |
|         PINnUSB|
```

## Send text over USB

Open **PICnUSB CDC LCD** or the host's generic USB serial port with DTR asserted
and flow control disabled. Any baud rate works with native USB. The bench VID
and PID are shared with CDC Sense, so a host may reuse its previous port name.
Use `*IDN?` to identify the firmware running on that port.

| Command | Result |
| --- | --- |
| `*IDN?` | `PICnUSB LCD, MaxEELabs, 1.0.0` |
| `LCD:LINE1 Hello` | Replaces the first row with `Hello` |
| `LCD:LINE2 Second row` | Replaces the second row with `Second row` |
| `LCD:LINE1` or `LCD:LINE2` | Clears the selected row |

End commands with CR, LF, or CRLF. Command names are case-insensitive.
Each row accepts up to 16 printable ASCII characters. Text keeps its case
and spaces after the first separator. Short writes pad the selected row with
spaces. Successful writes are silent. Invalid commands and overlong text return
`ERR`. Replies end in CRLF.

If the firmware cannot communicate with the display, the onboard RGB LED
flashes dim red three times, pauses, and repeats. The port still answers `*IDN?`.
Row writes return `WAIT lcd` while the display is unavailable or if a transfer
fails. After recovery the LED goes dark and the startup text reappears. Resend
any writes that returned `WAIT lcd`.

For a disconnected-display check, leave 4.7 kΩ pull-ups from SDA and SCL to
VMCU on the PICnUSB side so the bus still has defined idle levels without the
display connected.

## Display variants

The example checks 7-bit addresses `0x20`–`0x27` and uses the first device
that acknowledges. Connect a single PCF8574T display to the bus for this demo.
If you have a PCF8574A variant, set `kFirstPcfAddress` to `0x38` and
`kLastPcfAddress` to `0x3F`. [Address settings](app/lcd_display.c) · [PCF8574 address table](https://www.ti.com/lit/ds/symlink/pcf8574.pdf) · [PCF8574A address table](https://www.ti.com/lit/ds/symlink/pcf8574a.pdf)

The driver assumes the common PCF8574-to-LCD wiring. P0 drives RS, P1 drives
R/W, P2 drives E, P3 enables the backlight when high, and P4–P7 drive D4–D7.
If your module uses a different mapping or backlight polarity, adjust the
port values in [lcd/lcd.c](lcd/lcd.c). If the backlight comes on and the text
is faint or missing, adjust the LCD contrast trimmer if fitted.
