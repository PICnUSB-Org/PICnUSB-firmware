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
 * @file status_led.c
 * @brief Render the USB indicator and solid RGB output without blocking polling.
 */
#include "status_led.h"

#include <xc.h>

// 128 steps at 32 ms give a little over four seconds per breath.
enum {
    kFadeHalfSteps = 64,
    kFadeSteps = 2 * kFadeHalfSteps,
    kFadeStepMs = 32
};

typedef enum {
    kUnconfigured,
    kConfigured,
    kSuspended
} StatusLedState;

// Settings and rendering state belong to the main loop.
static StatusLedSettings settings;
static StatusLedState last_state;
static uint16_t last_step_at;
static uint8_t phase;
static bool frame_pending;

// The Timer2 ISR updates this tick counter while the main loop polls USB.
static volatile uint16_t milliseconds;

/**
 * @brief Read the wrapping millisecond counter atomically.
 * @return Timer2 ticks since initialization, modulo 65536.
 */
static uint16_t Milliseconds(void) {
    bool interrupts_enabled = INTCONbits.GIE;
    INTCONbits.GIE = 0;
    uint16_t now = milliseconds;
    INTCONbits.GIE = interrupts_enabled;

    return now;
}

/**
 * @brief Count milliseconds independently of USB polling and SOF.
 * @note Interrupt context. The ISR leaves USB and RGB work to the main loop.
 */
void __interrupt() StatusLedInterrupt(void) {
    if (PIE1bits.TMR2IE && PIR1bits.TMR2IF) {
        PIR1bits.TMR2IF = 0;
        ++milliseconds;
    }
}

void StatusLedInit(void) {
    BoardLedInit();

    // Fosc/4 = 12 MHz; prescale 16, period 250, postscale 3 gives 1 ms.
    INTCONbits.GIE = 0;
    PIE2bits.USBIE = 0;
    milliseconds = 0;
    T2CON = 0;
    PR2 = 249;
    TMR2 = 0;
    PIR1bits.TMR2IF = 0;
    T2CON = 0x16;
    PIE1bits.TMR2IE = 1;
    INTCONbits.PEIE = 1;
    INTCONbits.GIE = 1;

    last_state = kUnconfigured;
    StatusLedResetColor();
}

void StatusLedResetColor(void) {
    settings = (StatusLedSettings){{0, 255, 0}, 255, false};
    last_step_at = Milliseconds();
    phase = 0;
    frame_pending = true;
}

void StatusLedSetColor(BoardLedColor color) {
    settings.color = color;
    settings.solid = true;
    frame_pending = true;
}

void StatusLedSetBrightness(uint8_t brightness) {
    settings.brightness = brightness;
    frame_pending = frame_pending || settings.solid;
}

StatusLedSettings StatusLedGetSettings(void) {
    return settings;
}

/**
 * @brief Apply 8-bit linear brightness before handing the RGB byte to the driver.
 * @param channel Unscaled channel value.
 * @param brightness Linear brightness from 0 to 255.
 * @return Scaled channel rounded to the nearest byte.
 */
static uint8_t ScaleChannel(uint8_t channel, uint8_t brightness) {
    return (uint8_t)(((uint16_t)channel * brightness + 127u) / 255u);
}

void StatusLedTasks(bool configured, bool suspended) {
    StatusLedState state = kUnconfigured;
    if (configured) {
        state = suspended ? kSuspended : kConfigured;
    }

    uint16_t now = Milliseconds();
    bool solid = state == kConfigured && settings.solid;
    if (state != last_state) {
        if (state == kUnconfigured) {
            StatusLedResetColor();
        }
        last_state = state;
        last_step_at = now;
        phase = 0;
    } else if (!frame_pending) {
        if (state == kSuspended || solid ||
            (uint16_t)(now - last_step_at) < kFadeStepMs) {
            return;
        }

        last_step_at += kFadeStepMs;
        phase = (phase + 1u) % kFadeSteps;
    }

    BoardLedColor color = {0, 0, 0};
    if (solid) {
        color.red = ScaleChannel(settings.color.red, settings.brightness);
        color.green = ScaleChannel(settings.color.green, settings.brightness);
        color.blue = ScaleChannel(settings.color.blue, settings.brightness);
    } else if (state != kSuspended) {
        // The squared ramp softens the transition near black and peaks at 80.
        uint8_t level = phase <= kFadeHalfSteps ? phase : kFadeSteps - phase;
        uint8_t intensity = ((uint16_t)level * level * 5u + 128u) / 256u;
        if (state == kConfigured) {
            color.green = intensity;
        } else {
            color.red = intensity;
        }
    }

    BoardLedSet(color);
    frame_pending = false;
}
