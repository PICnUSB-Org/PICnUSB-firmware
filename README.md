# PICnUSB firmware

Firmware examples for the PICnUSB board with a 14-pin PIC16F1455. Each example builds as a separate image through its MPLAB configuration.

| Example | MPLAB configuration | Outputs |
| --- | --- | --- |
| [CDC Sense](examples/cdc-sense/) | `default` | `out/PICnUSB/default.hex` and `out/PICnUSB/default.elf` |
| [I²C LCD](examples/lcd-i2c/README.md) | `lcd-i2c` | `out/PICnUSB/lcd-i2c.hex` and `out/PICnUSB/lcd-i2c.elf` |

## Try CDC Sense

Program the `default` image and connect the board by USB. Open **PICnUSB CDC
Sense** or **USB Serial Device** in a terminal with DTR asserted and flow
control disabled. Any baud rate works with native USB. Commands are
case-insensitive and accept CR, LF or CRLF. Replies end in CRLF.

| Command | Reply or action |
| --- | --- |
| `*IDN?` | `PICnUSB, MaxEELabs, 1.0.0` |
| `MEAS:LIGHT? 1` | Latest raw light ADC count, 0–1023 |
| `MEAS:TEMP? 1` | Latest raw thermistor ADC count, 0–1023 |
| `RGB?` | Color, effect and solid brightness, for example `0,255,0,BREATHE,255` |
| `RGB:COLOR?` | Unscaled color as `R,G,B` |
| `RGB:COLOR 0,0,255` | Set a solid blue color. Each channel accepts 0–255. |
| `RGB:BRI?` | Stored solid brightness, 0–255 |
| `RGB:BRI 128` | Set solid brightness. The value also applies to the next solid color. |
| `RGB:EFFECT?` | `BREATHE` or `SOLID` |

Successful RGB writes send no reply. Malformed commands return `ERR`.
Measurements return `WAIT adc` until the first pair is ready.

The onboard LED breathes red before USB is configured and green once configured,
even with the terminal closed. A solid color overrides the green breath. The
default solid brightness is 255, and brightness 0 turns solid output dark.
Closing the terminal preserves RGB settings. USB suspend blanks the LED until
resume. Loss of USB configuration or re-enumeration resets the RGB settings.

Pin 7 is RC3/AN7 and pin 3 is RA4/AN3. The ADC uses VDD and VSS as its references.
Bridge JP1 for the onboard phototransistor on pin 7 and JP2 for the onboard
thermistor on pin 3. [Board schematic](https://github.com/PICnUSB-Org/PICnUSB-hardware/blob/main/electronics/exports/schematic.pdf)

## Build in VS Code

1. Open the firmware checkout in VS Code and install the **Microchip MPLAB Extension Pack**. Copy [.vscode/settings.example.json](.vscode/settings.example.json) to `.vscode/settings.json` or merge it with your local settings. [Microchip setup guide](https://developerhelp.microchip.com/xwiki/bin/view/software-tools/ides/extensions/get-started/)
2. In the MPLAB Projects view, select **PICnUSB / default**. Verify that Project Properties selects **PIC16F1455**, **XC8 3.10**, and **Microchip/PIC12-16F1xxx_DFP 1.10.270**. Install any missing tools or packs through MPLAB.
3. Run **MPLAB CMake: Build (Production)**. The first configure downloads the pinned PIC16-RGB and MLA USB archives. You can build with the programmer disconnected.

If CMake cannot find Ninja, add its directory to `cmake.configureEnvironment.PATH` in your local VS Code settings. Set `cmake.cmakePath` if MPLAB cannot find CMake.

## Build from the command line

Use Node.js 24 and install the tools and pack declared by the project. CI builds the same project and uploads the ELF and HEX.

```sh
npm install --global @mplab/cli@0.9.6
mplab apps install cmake@4.5.0
mplab apps install ninja@1.13.2
mplab apps install make@4.4.1
mplab apps install --project .vscode/PICnUSB.mplab.json
mplab packs install --project .vscode/PICnUSB.mplab.json
mplab project build .vscode/PICnUSB.mplab.json --configuration default
```

The tracked [CMake hook](cmake/PICnUSB/default/user.cmake) pins both libraries and sets the USB ID. To use local checkouts at the pinned revisions, generate the MPLAB files, then configure from `cmake/PICnUSB/default` with the absolute paths to the libraries.

```sh
cmake --preset PICnUSB_default_conf \
  "-DFETCHCONTENT_SOURCE_DIR_PIC16_RGB:PATH=/absolute/path/to/PIC16-RGB" \
  "-DFETCHCONTENT_SOURCE_DIR_MLA_USB:PATH=/absolute/path/to/mla_usb"
cmake --build ../../../_build/PICnUSB/default
```

CDC Sense uses Microchip's CDC demo ID `04D8:000A` for bench builds. Add `-DPICNUSB_USB_VID=<vid> -DPICNUSB_USB_PID=<pid>` with your assigned values to the CMake configure command to override it. [Microchip USB ID licensing](https://www.microchip.com/usblicensing/)

## Source layout

- `examples/cdc-sense/app/` contains the entry point, CDC session handling, and status LED behavior.
- `examples/cdc-sense/sense/` contains ADC sampling, command parsing, and raw count formatting.
- `examples/lcd-i2c/` contains the LCD demo, MSSP I²C driver and wiring guide.
- `src/board/` contains shared clock and onboard LED drivers.
- `src/usb/` contains shared CDC descriptors and MLA configuration.

## Add an example

1. Add `examples/<name>/app/main.c` and group the example's peripheral and protocol code in subdirectories of `examples/<name>/`. Reuse the clock and LED code under [src/board](src/board/).
2. Add a file set to [.vscode/PICnUSB.mplab.json](.vscode/PICnUSB.mplab.json) that selects the new example directory recursively and the files it uses under `src/board/`. Add a matching configuration with its own image path under `out/PICnUSB/`.
3. Put that configuration's dependencies and includes in `cmake/PICnUSB/<configuration>/user.cmake`. Follow the default hook to attach sources, includes, and pinned libraries to the generated compile target.
4. Select the configuration in VS Code or build it with `--configuration <configuration>`. Register its outputs in CI when adding it as a supported example.

## Program and validate

Connect the PICkit Basic to ICSP and power the target. Select the probe serial number in MPLAB Project Properties and run **MPLAB: Program device**. The project uses low-voltage entry and minimum programming speed. Local tool settings, generated CMake files, and build output are ignored.

To verify readings on hardware, send `MEAS:LIGHT? 1` while covering the
phototransistor and `MEAS:TEMP? 1` while warming the thermistor. Check that each
count responds. Verify that green breathing starts before the terminal opens.
Set solid blue and confirm that it persists after closing the terminal. Check
that USB suspend blanks the LED and that re-enumeration returns it to green
breathing.

Run the protocol and RGB lifecycle tests with a native C compiler.

```sh
mkdir -p _build
cc -std=c99 -Wall -Wextra -Werror -I tests/mocks -I src/board \
  -I examples/cdc-sense/app -I examples/cdc-sense/sense \
  tests/cdc_sense_test.c examples/cdc-sense/sense/sense.c \
  examples/cdc-sense/app/status_led.c -o _build/cdc-sense-test
_build/cdc-sense-test
```

## Licence and contributions

Copyright 2026 Maxim Pavlov (MaxEELabs). Licensed under the [Apache License, Version 2.0](LICENSE). See [NOTICE](NOTICE) for attribution and [CONTRIBUTING.md](CONTRIBUTING.md) for the DCO and validation steps.
