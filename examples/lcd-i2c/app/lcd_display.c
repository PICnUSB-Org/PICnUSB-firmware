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
    kReady,
    kClear,
    kTyping,
    kWrap,
    kBlink,
} DisplayState;

// Discovery and timing state belong to the display poller in main context.
static DisplayState display_state;
static uint8_t address;
static uint8_t init_step;
static uint8_t wait_ticks;
static uint8_t blink_step;

// The active message survives CDC session resets until completion or failure.
static char display_text[kLcdMaxText];
static uint8_t text_length;
static uint8_t position;
static uint8_t spacing_ms;
static uint8_t elapsed_ms;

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

bool LcdDisplaySubmit(const char *text, uint8_t length, uint8_t interval_ms) {
    if (display_state != kReady || length > kLcdMaxText || interval_ms > 100) {
        return false;
    }

    memcpy(display_text, text, length);
    text_length = length;
    position = 0;
    spacing_ms = interval_ms;
    display_state = kClear;
    return true;
}

bool LcdDisplayIsWriting(void) {
    return display_state == kClear || display_state == kTyping ||
           display_state == kWrap;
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
 * @brief Finish initialization with a blank display and blinking cursor.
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

    display_state = kReady;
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
 * @brief Advance a message by at most one LCD transfer between USB polls.
 * @param tick True if Timer2 elapsed since the previous poll.
 * @return A one-shot result after the cursor settles or a transfer fails.
 */
static LcdWriteEvent PrintAdvance(bool tick) {
    if (display_state == kClear) {
        if (!LcdClear(address)) {
            StartBlink();
            return kLcdWriteFailed;
        }

        wait_ticks = kLcdClearTicks;
        elapsed_ms = spacing_ms;  // First character follows the clear delay.
        display_state = kTyping;
        return kLcdNoWriteEvent;
    }

    // Carry fractional ticks forward for intervals such as 7 ms.
    if (tick && elapsed_ms < spacing_ms) {
        elapsed_ms += kLcdTickMs;
    }

    if (display_state == kWrap) {
        // DDRAM after column 16 is off-screen, even for an exact row of text.
        if (!LcdSetRow(address, 1)) {
            StartBlink();
            return kLcdWriteFailed;
        }

        display_state = kTyping;
    } else if (position < text_length) {
        if (elapsed_ms < spacing_ms) {
            return kLcdNoWriteEvent;
        }

        if (!LcdWriteChar(address, display_text[position])) {
            StartBlink();
            return kLcdWriteFailed;
        }

        elapsed_ms -= spacing_ms;
        if (++position == kLcdColumns) {
            display_state = kWrap;
            return kLcdNoWriteEvent;
        }
    }

    if (position < text_length) {
        return kLcdNoWriteEvent;
    }

    display_state = kReady;
    return kLcdWriteComplete;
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

        case kClear:
        case kTyping:
        case kWrap:
            return PrintAdvance(tick);

        case kBlink:
            BlinkAdvance();
            break;

        case kReady:
            break;
    }

    return kLcdNoWriteEvent;
}
