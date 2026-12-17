/*
 * Copyright 2026 Maxim Pavlov (MaxEELabs)
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file lcd.c
 * @brief Drive an HD44780-compatible LCD through the PCF8574T.
 */
#include "lcd.h"

#include "i2c.h"

enum {
    kRegisterSelect = 1u << 0,
    kEnable = 1u << 2,
    kBacklightOn = 1u << 3,
    kDataShift = 4,
    kFunctionSet = 0x28,  // 4-bit interface, two rows, 5x8 characters.
    kDisplayOff = 0x08,
    kClearDisplay = 0x01,
    kEntryMode = 0x06,  // Advance cursor after each character.
    kDisplayOn = 0x0F,  // Keep the underline visible between block blinks.
    kSetDdram = 0x80,
    kSecondRow = 0x40,
};

/**
 * @brief Send one nibble with the selected register and strobe E.
 * @return True when the expander acknowledges all port writes.
 */
static bool WriteNibble(uint8_t address, uint8_t nibble, uint8_t control) {
    // P1 (R/W) stays low. The LCD latches D4-D7 on the falling edge of E.
    uint8_t port = (uint8_t)((nibble << kDataShift) | control | kBacklightOn);
    return I2cWriteByte(address, port) &&
           I2cWriteByte(address, (uint8_t)(port | kEnable)) &&
           I2cWriteByte(address, port);
}

/**
 * @brief Send an LCD instruction or character as two successive nibbles.
 * @return True when both nibbles are sent successfully.
 */
static bool WriteByte(uint8_t address, uint8_t value, uint8_t control) {
    // The I2C transfer time also covers ordinary LCD instruction delays.
    return WriteNibble(address, value >> 4, control) &&
           WriteNibble(address, value & 0x0F, control);
}

LcdInitResult LcdInitAdvance(uint8_t address, uint8_t *step,
                              uint8_t *wait_ticks) {
    // Idle port, four raw nibbles to select 4-bit mode, then full commands.
    static const uint8_t sequence[] = {
        kBacklightOn, 0x03, 0x03, 0x03, 0x02, kFunctionSet,
        kDisplayOff, kClearDisplay, kEntryMode, kDisplayOn,
    };

    uint8_t index = *step;
    uint8_t value = sequence[index];
    bool ok;
    if (index == 0) {
        ok = I2cWriteByte(address, value);
    } else if (index <= 4) {
        ok = WriteNibble(address, value, 0);
    } else {
        ok = WriteByte(address, value, 0);
    }

    if (!ok) {
        return kLcdInitFailed;
    }

    // Two tick boundaries guarantee at least 5 ms, covering the startup
    // strobes that need extra settling and the clear-display instruction.
    *wait_ticks = (index == 1 || index == 2) ? 2 : 0;
    if (index == 7) {
        *wait_ticks = kLcdClearTicks;
    }
    ++*step;
    return *step == sizeof(sequence) ? kLcdInitReady : kLcdInitPending;
}

bool LcdClear(uint8_t address) {
    return WriteByte(address, kClearDisplay, 0);
}

bool LcdSetRow(uint8_t address, uint8_t row) {
    return WriteByte(address, row == 0 ? kSetDdram : kSetDdram | kSecondRow, 0);
}

bool LcdWriteChar(uint8_t address, char character) {
    return WriteByte(address, (uint8_t)character, kRegisterSelect);
}
