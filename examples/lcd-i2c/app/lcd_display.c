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
 * @file lcd_display.c
 * @brief Schedule display and indicator work between USB polls.
 */
#include "lcd_display.h"

#include <string.h>

#include <xc.h>

#include "board_led.h"
#include "i2c.h"
#include "lcd_command.h"

enum {
    kFirstPcfAddress = 0x20,
    kLastPcfAddress = 0x27,
    kPowerUpMs = 50,
    kErrorRed = 51,  // 20% of the 8-bit red channel.
    kBlinkTransitions = 6,
    kBlinkMs = 100,
    kRetryPauseMs = 600,
};

typedef enum {
    kPowerUp,
    kScan,
    kInit,
    kStartup,
    kReady,
    kWriteCommand,
    kBlink,
} DisplayState;

// Discovery and timing state belong to the display poller in main context.
static DisplayState display_state;
static uint8_t address;
static uint8_t init_step;
static uint8_t wait_ticks;
static uint8_t blink_step;

// The display owns the active row buffer until the final byte or a bus error.
static uint8_t display_row;
static uint8_t display_column;
static char display_text[kLcdColumns];

void LcdDisplayInit(void) {
    BoardLedInit();

    display_state = kPowerUp;
    wait_ticks = kPowerUpMs / kLcdTickMs;

    // Fosc/4 = 12 MHz. Prescale 16, period 250, postscale 15 gives 5 ms.
    T2CON = 0;
    PR2 = 249;
    TMR2 = 0;
    PIR1bits.TMR2IF = 0;
    T2CON = 0x76;
}

/**
 * @brief Start a row at its first column before writing any data.
 * @param row Zero-based row number.
 */
static void StartRow(uint8_t row) {
    display_row = row;
    display_column = kLcdColumns;  // Sentinel for the pending cursor command.
}

bool LcdDisplaySubmitRow(uint8_t row, const char text[kLcdColumns]) {
    if (display_state != kReady || row > 1) {
        return false;
    }

    memcpy(display_text, text, sizeof(display_text));
    StartRow(row);
    display_state = kWriteCommand;
    return true;
}

bool LcdDisplayIsWriting(void) {
    return display_state == kWriteCommand;
}

/**
 * @brief Reset the bus and restart discovery at the first PCF8574T address.
 */
static void StartScan(void) {
    I2cInit();
    address = kFirstPcfAddress;
    display_state = kScan;
}

/**
 * @brief Begin a fresh series of error blinks after a display failure.
 */
static void StartBlink(void) {
    blink_step = 0;
    display_state = kBlink;
}

/**
 * @brief Probe one address and advance discovery or start the error pattern.
 */
static void ScanAdvance(void) {
    if (I2cProbe(address)) {
        init_step = 0;
        display_state = kInit;
        return;
    }

    if (address == kLastPcfAddress) {
        StartBlink();
        return;
    }

    ++address;
}

/**
 * @brief Run an initialization step and prepare the first startup row.
 */
static void InitAdvance(void) {
    LcdInitResult result = LcdInitAdvance(address, &init_step, &wait_ticks);
    if (result == kLcdInitFailed) {
        StartBlink();
        return;
    }
    if (result != kLcdInitReady) {
        return;
    }

    StartRow(0);
    LcdStartupRow(0, display_text);
    display_state = kStartup;
}

/**
 * @brief Switch the pixel to its next color or retry after the pause.
 */
static void BlinkAdvance(void) {
    if (blink_step == kBlinkTransitions) {
        StartScan();
        return;
    }

    uint8_t red = (blink_step & 1u) == 0 ? kErrorRed : 0;
    BoardLedSet((BoardLedColor){red, 0, 0});
    ++blink_step;
    wait_ticks = (blink_step == kBlinkTransitions ? kRetryPauseMs : kBlinkMs)
                 / kLcdTickMs;
}

/**
 * @brief Send the next cursor command or data byte of the active row.
 * @return False if the I2C transfer fails.
 */
static bool SendRowByte(void) {
    if (display_column == kLcdColumns) {
        display_column = 0;
        return LcdSetRow(address, display_row);
    }

    return LcdWriteChar(address, display_text[display_column++]);
}

/**
 * @brief Update the row and release it on completion or a bus fault.
 * @return A one-shot event for a host row write, including a failed transfer.
 */
static LcdWriteEvent RowAdvance(void) {
    bool host_write = LcdDisplayIsWriting();
    if (!SendRowByte()) {
        StartBlink();
        return host_write ? kLcdWriteFailed : kLcdNoWriteEvent;
    }
    if (display_column != kLcdColumns) {
        return kLcdNoWriteEvent;
    }

    if (!host_write && display_row == 0) {
        StartRow(1);
        LcdStartupRow(1, display_text);
        return kLcdNoWriteEvent;
    }

    display_state = kReady;
    return host_write ? kLcdWriteComplete : kLcdNoWriteEvent;
}

LcdWriteEvent LcdDisplayTasks(void) {
    bool tick = PIR1bits.TMR2IF;
    if (tick) {
        PIR1bits.TMR2IF = 0;
    }

    if (wait_ticks != 0 && (!tick || --wait_ticks != 0)) {
        return kLcdNoWriteEvent;
    }

    switch (display_state) {
        case kPowerUp:
            StartScan();
            break;

        case kScan:
            ScanAdvance();
            break;

        case kInit:
            InitAdvance();
            break;

        case kStartup:
        case kWriteCommand:
            return RowAdvance();

        case kBlink:
            BlinkAdvance();
            break;

        case kReady:
            break;
    }

    return kLcdNoWriteEvent;
}
