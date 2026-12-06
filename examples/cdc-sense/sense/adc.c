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
 * @file adc.c
 * @brief Poll thermistor AN3 and light sensor AN7 without interrupts.
 */
#include "adc.h"

#include <xc.h>

#include "board.h"

// Main-owned snapshot, never modified from an interrupt or USB callback.
static uint16_t latest_temperature;

static uint16_t latest_light;

// Publish only complete pairs, leaving the previous pair intact during AN7.
static uint16_t pending_temperature;

static bool sampling_light;

static bool valid;

void SenseAdcInit(void) {
    valid = false;
    sampling_light = false;
    ADCON0 = 0;
    PIE1bits.ADIE = 0;
    PIR1bits.ADIF = 0;
    TRISAbits.TRISA4 = 1;
    WPUAbits.WPUA4 = 0;
    ANSELAbits.ANSA4 = 1;
    TRISCbits.TRISC3 = 1;
    ANSELCbits.ANSC3 = 1;

    // Right justified, FOSC/64 gives TAD=1.333 us; references are VDD and VSS.
    ADCON1 = 0xe0;
    ADCON2 = 0;
    ADCON0 = 0x0d; // CHS=3 (AN3), ADON=1, GO=0.
    __delay_ms(10);
    ADCON0bits.GO = 1;
}

void SenseAdcTasks(void) {
    if (ADCON0bits.GO) {
        return;
    }

    uint16_t raw = ((uint16_t)ADRESH << 8) | ADRESL;
    if (sampling_light) {
        latest_temperature = pending_temperature;
        latest_light = raw;
        valid = true;
    } else {
        pending_temperature = raw;
    }
    PIR1bits.ADIF = 0;

    sampling_light = !sampling_light;
    ADCON0 = sampling_light ? 0x1d : 0x0d;

    // Acquire after each channel change before starting the next conversion.
    __delay_us(20);
    ADCON0bits.GO = 1;
}

bool SenseAdcLatest(uint16_t *light, uint16_t *temperature) {
    if (!valid || temperature == 0 || light == 0) {
        return false;
    }

    *temperature = latest_temperature;
    *light = latest_light;
    return true;
}
