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

#include "xc.h"
#include "board_led.h"
#include "i2c.h"
#include "lcd.h"
#include "lcd_command.h"
#include "lcd_display.h"

MockPir1 PIR1bits;
uint8_t T2CON, TMR2, PR2;

static LcdArguments args;
static uint8_t port_writes[6 * (kLcdMaxText + 2)];
static size_t port_count;
static bool acknowledge = true;

void BoardLedInit(void) {}

void BoardLedSet(BoardLedColor color) {
    (void)color;
}

void I2cInit(void) {}

bool I2cProbe(uint8_t address) {
    return address == 0x27;
}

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
        LcdCommand next = LcdCommandFeed((uint8_t)*text++, &args);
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
 * @brief Simulate Timer2 boundaries independently of foreground polls.
 */
static LcdWriteEvent Poll(bool tick) {
    PIR1bits.TMR2IF = tick;
    return LcdDisplayTasks();
}

/**
 * @brief Exercise a whole print, including clear settling and visible wrapping.
 */
static void ExpectPrint(uint8_t length, uint8_t interval) {
    const char *text = "0123456789ABCDEFabcdefghijklmno";
    port_count = 0;
    assert(LcdDisplaySubmit(text, length, interval));
    assert(!LcdDisplaySubmit(text, 1, interval));
    assert(Poll(false) == kLcdNoWriteEvent);
    ExpectLcdByte(0, 0x01, 0);
    assert(Poll(true) == kLcdNoWriteEvent);
    assert(port_count == 6);

    LcdWriteEvent event = Poll(true);
    size_t index = 1;
    unsigned ticks = 0;
    for (uint8_t i = 0; i < length; ++i) {
        while (ticks * kLcdTickMs < i * interval) {
            assert(port_count == index * 6);
            assert(event == kLcdNoWriteEvent);
            event = Poll(true);
            ++ticks;
        }
        if (port_count == index * 6) {
            event = Poll(false);
        }

        assert(port_count == (index + 1) * 6);
        ExpectLcdByte(index++, (uint8_t)text[i], 1);
        if (i + 1 == kLcdColumns) {
            assert(event == kLcdNoWriteEvent);
            event = Poll(false);
            ExpectLcdByte(index++, 0xC0, 0);
        }
    }

    assert(event == kLcdWriteComplete);
    assert(!LcdDisplayIsWriting());
    assert(Poll(false) == kLcdNoWriteEvent);
    assert(port_count == index * 6);
}

/**
 * @brief Verify discovery and the final cursor/blink instruction.
 */
static void ExpectStartup(void) {
    port_count = 0;
    for (unsigned i = 0; i < 250; ++i) {
        assert(Poll(true) == kLcdNoWriteEvent);
    }
    assert(port_count == 13 + 5 * 6);
    ExpectNibble(1, 0x38);
    ExpectNibble(10, 0x28);
    ExpectNibble(37, 0x08);
    ExpectNibble(40, 0xF8);
}

int main(void) {
    ExpectFeed("*iDn?\r\n", kLcdCommandIdentify);
    ExpectFeed("lcd:pr", kLcdCommandPending);
    ExpectFeed("int  MiXeD \n", kLcdCommandPrint);
    assert(args.length == 7 && memcmp(args.text, " MiXeD ", 7) == 0);
    ExpectFeed("LCD:PRINT\r\n", kLcdCommandPrint);
    assert(args.length == 0);
    ExpectFeed("LCD:PRINT \n", kLcdCommandPrint);
    assert(args.length == 0);
    ExpectFeed("LCD:PRINT 0123456789ABCDEFabcdefghijklmno\r", kLcdCommandPrint);
    assert(args.length == 31 && args.text[30] == 'o');
    ExpectFeed("LCD:PRINT 0123456789ABCDEFabcdefghijklmnop\n", kLcdCommandInvalid);
    ExpectFeed("LCD:LINE1 Hi\n", kLcdCommandInvalid);
    ExpectFeed("LCD:LINE2 Hi\n", kLcdCommandInvalid);
    ExpectFeed("LCD:PRINT?\n", kLcdCommandInvalid);
    ExpectFeed("LCD:PRINT\tbad\n", kLcdCommandInvalid);
    ExpectFeed("LCD:PRINT held", kLcdCommandPending);
    LcdCommandReset();
    ExpectFeed("\r\n", kLcdCommandPending);

    ExpectFeed("lcd:speed?\n", kLcdCommandSpeedQuery);
    ExpectFeed("LCD:SPEED 0\n", kLcdCommandSpeed);
    assert(args.interval_ms == 0);
    ExpectFeed("LCD:SPEED 1\n", kLcdCommandSpeed);
    assert(args.interval_ms == 1);
    ExpectFeed("LCD:SPEED 5\n", kLcdCommandSpeed);
    assert(args.interval_ms == 5);
    ExpectFeed("LCD:SPEED 40\n", kLcdCommandSpeed);
    assert(args.interval_ms == 40);
    ExpectFeed("LCD:SPEED 99\n", kLcdCommandSpeed);
    assert(args.interval_ms == 99);
    ExpectFeed("LCD:SPEED 100\n", kLcdCommandSpeed);
    assert(args.interval_ms == 100);
    ExpectFeed("LCD:SPEED 101\n", kLcdCommandInvalid);
    ExpectFeed("LCD:SPEED 256\n", kLcdCommandInvalid);
    ExpectFeed("LCD:SPEED -1\n", kLcdCommandInvalid);
    ExpectFeed("LCD:SPEED 3.5\n", kLcdCommandInvalid);
    ExpectFeed("LCD:SPEED\n", kLcdCommandInvalid);
    ExpectFeed("LCD:SPEED \n", kLcdCommandInvalid);
    assert(args.interval_ms == 100);

    uint8_t step = 0;
    uint8_t wait = 0;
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

    LcdDisplayInit();
    ExpectStartup();
    ExpectPrint(0, 40);
    ExpectPrint(1, 100);
    ExpectPrint(15, 5);
    ExpectPrint(16, 40);
    ExpectPrint(17, 100);
    ExpectPrint(30, 99);
    ExpectPrint(31, 1);
    ExpectPrint(31, 0);
    assert(!LcdDisplaySubmit("x", 32, 0));

    port_count = 0;
    acknowledge = false;
    assert(LcdDisplaySubmit("x", 1, 0));
    assert(Poll(false) == kLcdWriteFailed);
    assert(!LcdDisplaySubmit("x", 1, 0));
    acknowledge = true;
    ExpectStartup();
    ExpectPrint(1, 0);
    return 0;
}
