# I²C LCD

The `lcd-i2c` example turns on the backlight of a 5 V Surenoo SLC1602Q 16×2 display
with a PCF8574T I²C expander and types messages received over USB serial. The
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
and a cursor blinks in the upper-left corner of the blank display.

## Send text over USB

Open **PICnUSB CDC LCD** or the host's generic USB serial port with DTR asserted
and flow control disabled. Any baud rate works with native USB. The bench VID
and PID are shared with CDC Sense, so a host may reuse its previous port name.
Use `*IDN?` to identify the firmware running on that port.

| Command | Result |
| --- | --- |
| `*IDN?` | `PICnUSB LCD, MaxEELabs, 1.0.0` |
| `LCD:PRINT Hello` | Clears both rows and types `Hello` from the top left |
| `LCD:PRINT` | Clears the display and returns the cursor to the top left |
| `LCD:SPEED 40` | Sets the interval between characters in milliseconds (default 40) |
| `LCD:SPEED 0` | Prints as fast as the display allows |
| `LCD:SPEED?` | Returns the current interval as a decimal integer |

End commands with CR, LF, or CRLF. Command names are case-insensitive.
Each message accepts up to 31 printable ASCII characters. Text keeps its case
and all spaces after the first separator. The blinking cursor moves to the
start of the second row after character 16. At 31 characters it occupies the
last cell. For example, `LCD:PRINT 0123456789ABCDEFHello` displays the
following, with `█` marking the cursor.

```text
|0123456789ABCDEF|
|Hello█          |
```

Set the interval to an integer from 0 to 100 ms. The firmware uses a 5 ms
timer and carries fractional ticks between characters. At short intervals
the I²C transfer time limits the actual speed. Commands run in order, so a
speed change applies to the next message. The setting survives reconnects
and resets to 40 ms on firmware restart.

Successful writes are silent. Invalid commands, overlong messages and invalid
intervals return `ERR` without changing the display or speed. Replies end in CRLF.

If the firmware cannot communicate with the display, the onboard RGB LED
flashes dim red three times, pauses, and repeats. The port still answers `*IDN?`.
Prints return `WAIT lcd` while the display is unavailable or if a transfer
fails. After recovery the LED goes dark and the blank display shows the
blinking cursor again. Resend any writes that returned `WAIT lcd`.

For a disconnected-display check, leave 4.7 kΩ pull-ups from SDA and SCL to
VMCU on the PICnUSB side so the bus still has defined idle levels without the
display connected.

## Use the LCD as a Codex activity monitor

The [Codex LCD skill](skills/codex-lcd/SKILL.md) shows the active model on the first
row and the current activity and elapsed time on the second. A moving marker
updates about every two seconds. The final screen stays until the next prompt.

```text
|GPT-6.3 Astra  /|
|Building  00:18█|
```

### Install on Windows

Use Python 3.10 or later with pip and a local Codex installation that supports
[command hooks](https://developers.openai.com/codex/hooks/). Close any serial
terminal using the LCD. From the firmware repository root, run

```sh
python -B examples/lcd-i2c/skills/codex-lcd/scripts/install.py
```

The installer installs pySerial 3.5 if needed, copies the skill into
`~/.codex/skills/codex-lcd` and adds six command hooks to `~/.codex/hooks.json`.
It respects `CODEX_HOME`. Re-run the command to update the installed copy.

Review and trust the LCD hooks in **Settings → Hooks** or use `/hooks` in the
CLI. Start a new session to pick up the skill and hooks. With the monitor
enabled, prompts in any local project start the display automatically.

| Ask Codex | Result |
| --- | --- |
| `LCD status` | Check the preference and probe for the LCD |
| `LCD status off` | Stop updates globally and clear the LCD if available |
| `LCD status on` | Resume updates from the next prompt |
| `enter the matrix` | When off, type `Wake up, Neo...` at 100 ms per character, then enable monitoring. The greeting stays until the next prompt. |
| `LCD clear` | Clear the screen until the next prompt |
| `LCD demo` | Run an eight-second animation with sample activities |

You can also run `python -B examples/lcd-i2c/skills/codex-lcd/scripts/worker.py demo`
directly. Substitute `on`, `off`, `status` or `clear` for `demo` as needed.

The monitor starts enabled. Hooks classify tools locally and save only
activity labels, model, timing, identifiers and control state under
`~/.codex/codex-lcd`. The latest prompt owns the display. Commands, prompts,
paths and replies stay off the screen. `Done!` means the turn ended. A
reported tool error can show `Check log`. Check Codex for the actual result.

The worker checks the USB ID and firmware identity on each update. It uses
`LCD:SPEED 0` when only the clock and spinner change. New prompts, model
changes, activities and results use `LCD:SPEED 20` (about 0.6 seconds for a
full screen). The worker restores the previous speed before closing the port.
It retries busy or missing displays during an active turn. After three failed
final updates or 30 minutes without a new event the worker exits.

### Uninstall

Run the following command to remove the installed skill and its hooks.
The local preference and pySerial remain available for reuse.

```sh
python -B examples/lcd-i2c/skills/codex-lcd/scripts/install.py --uninstall
```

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
