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
 * @file i2c.c
 * @brief Run bounded MSSP transactions on the PICnUSB LCD bus.
 */
#include "i2c.h"

#include <xc.h>

#include "board.h"

void I2cInit(void) {
    SSP1CON1bits.SSPEN = 0;
    ANSELCbits.ANSC0 = 0;
    ANSELCbits.ANSC1 = 0;
    TRISCbits.TRISC0 = 1;  // SCL on RC0 (J5 pin 8, PGED).
    TRISCbits.TRISC1 = 1;  // SDA on RC1 (J5 pin 10, PGEC).

    PIR1bits.SSP1IF = 0;
    PIR2bits.BCL1IF = 0;
    SSP1CON2 = 0;
    SSP1STATbits.SMP = 1;  // Standard-mode slew rate.
    SSP1ADD = (_XTAL_FREQ / (4UL * 100000UL)) - 1;
    SSP1CON1 = 0x28;  // Enable MSSP in I2C host mode.
}

/**
 * @brief Poll for the current hardware operation to complete.
 * @return True on completion. A collision or timeout disables MSSP.
 */
static bool WaitForMssp(void) {
    // A byte takes 90 us at 100 kHz. Bound the wait if a line is held low.
    for (uint8_t remaining = 100; remaining != 0; --remaining) {
        if (PIR2bits.BCL1IF || SSP1CON1bits.WCOL) {
            break;
        }
        if (PIR1bits.SSP1IF) {
            PIR1bits.SSP1IF = 0;
            return true;
        }
        __delay_us(10);
    }

    // Release SDA and SCL after a collision or timeout.
    SSP1CON1bits.SSPEN = 0;
    return false;
}

/**
 * @brief Send a byte in an active transaction and sample the peer's ACK.
 * @return True after a completed, acknowledged transfer.
 */
static bool SendByte(uint8_t value) {
    SSP1BUF = value;
    return WaitForMssp() && !SSP1CON2bits.ACKSTAT;
}

/**
 * @brief Send an address and, when requested, one data byte.
 * @return True if the address and any data were acknowledged and STOP completed.
 */
static bool Transfer(uint8_t address, bool write_data, uint8_t value) {
    if (!SSP1CON1bits.SSPEN) {
        return false;
    }

    SSP1CON2bits.SEN = 1;
    if (!WaitForMssp()) {
        return false;
    }

    bool ack = SendByte((uint8_t)(address << 1));
    if (ack && write_data) {
        ack = SendByte(value);
    }

    if (!SSP1CON1bits.SSPEN) {
        return false;
    }

    SSP1CON2bits.PEN = 1;  // Complete the transaction even after a NACK.
    return WaitForMssp() && ack;
}

bool I2cProbe(uint8_t address) {
    return Transfer(address, false, 0);
}

bool I2cWriteByte(uint8_t address, uint8_t value) {
    return Transfer(address, true, value);
}
