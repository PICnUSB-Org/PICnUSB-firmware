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
 * @file lcd_i2c_test.c
 * @brief Check terminal parsing and LCD transfers with a fake I2C bus.
 */
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "i2c.h"
#include "lcd.h"
#include "lcd_command.h"

static char row_text[kLcdColumns];
static uint8_t port_writes[6 * (kLcdColumns + 1)];
static size_t port_count;
static bool acknowledge = true;

/**
 * @brief Record a port write and return the configured acknowledgement.
 */
bool I2cWriteByte(uint8_t address, uint8_t value) {
    assert(address == 0x27);
    assert(port_count < sizeof(port_writes));
    port_writes[port_count++] = value;
    return acknowledge;
}

/**
 * @brief Verify the parser result from a chunk of terminal input.
 */
static void ExpectFeed(const char *text, LcdCommand expected) {
    LcdCommand command = kLcdCommandPending;
    while (*text != '\0') {
        LcdCommand next = LcdCommandFeed((uint8_t)*text++, row_text);
        if (next != kLcdCommandPending) {
            assert(command == kLcdCommandPending);
            command = next;
        }
    }
    assert(command == expected);
}

/**
 * @brief Verify the expander output around the LCD enable strobe.
 */
static void ExpectNibble(size_t offset, uint8_t port) {
    assert(port_writes[offset] == port);
    assert(port_writes[offset + 1] == (port | 0x04));
    assert(port_writes[offset + 2] == port);
}

/**
 * @brief Verify the register selection and both nibbles of an LCD byte.
 */
static void ExpectLcdByte(size_t index, uint8_t byte, uint8_t control) {
    ExpectNibble(index * 6, (byte & 0xF0) | 0x08 | control);
    ExpectNibble(index * 6 + 3, (uint8_t)(byte << 4) | 0x08 | control);
}

/**
 * @brief Check formatted row contents, the cursor command, and all data bytes.
 */
static void ExpectRowWrite(uint8_t row, uint8_t cursor, const char *expected) {
    assert(memcmp(row_text, expected, kLcdColumns) == 0);
    port_count = 0;
    assert(LcdSetRow(0x27, row));
    for (uint8_t i = 0; i < kLcdColumns; ++i) {
        assert(LcdWriteChar(0x27, row_text[i]));
    }
    assert(port_count == sizeof(port_writes));
    ExpectLcdByte(0, cursor, 0);
    for (uint8_t i = 0; i < kLcdColumns; ++i) {
        ExpectLcdByte(i + 1, (uint8_t)expected[i], 1);
    }
}

int main(void) {
    LcdStartupRow(0, row_text);
    ExpectRowWrite(0, 0x80, "MaxEELabs       ");
    LcdStartupRow(1, row_text);
    ExpectRowWrite(1, 0xC0, "         PINnUSB");

    ExpectFeed("*iDn?\r\n", kLcdCommandIdentify);
    ExpectFeed("lcd:li", kLcdCommandPending);
    ExpectFeed("ne1  MiXeD\n", kLcdCommandLine1);
    ExpectRowWrite(0, 0x80, " MiXeD          ");
    ExpectFeed("LCD:LINE2 0123456789ABCDEF\r", kLcdCommandLine2);
    ExpectRowWrite(1, 0xC0, "0123456789ABCDEF");
    ExpectFeed("LCD:LINE2 0123456789ABCDEFG\r\n", kLcdCommandInvalid);
    ExpectFeed("LCD:LINE0 Hi\n", kLcdCommandInvalid);
    ExpectFeed("LCD:LINE1?\n", kLcdCommandInvalid);
    ExpectFeed("LCD:LINE1\tbad\n", kLcdCommandInvalid);
    assert(memcmp(row_text, "0123456789ABCDEF", kLcdColumns) == 0);

    ExpectFeed("LCD:LINE1\r\n", kLcdCommandLine1);
    ExpectRowWrite(0, 0x80, "                ");
    ExpectFeed("LCD:LINE2 \n", kLcdCommandLine2);
    ExpectRowWrite(1, 0xC0, "                ");
    ExpectFeed("LCD:LINE1 held", kLcdCommandPending);
    LcdCommandReset();
    ExpectFeed("\r\n", kLcdCommandPending);

    uint8_t step = 0;
    uint8_t wait = 0;
    port_count = 0;
    acknowledge = false;
    assert(LcdInitAdvance(0x27, &step, &wait) == kLcdInitFailed);
    assert(step == 0);
    acknowledge = true;
    port_count = 0;
    while (LcdInitAdvance(0x27, &step, &wait) == kLcdInitPending) {
        assert(wait == (step == 2 || step == 3 || step == 8 ? 2 : 0));
    }
    assert(step == 10);
    assert(port_writes[0] == 0x08);
    ExpectNibble(1, 0x38);
    ExpectNibble(10, 0x28);
    return 0;
}
