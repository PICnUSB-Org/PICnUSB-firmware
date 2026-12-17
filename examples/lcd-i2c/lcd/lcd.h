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

#ifndef PICNUSB_LCD_I2C_LCD_H_
#define PICNUSB_LCD_I2C_LCD_H_

#include <stdbool.h>
#include <stdint.h>

enum {
    kLcdColumns = 16,
    kLcdMaxText = 2 * kLcdColumns - 1,  // Reserve the last cell for the cursor.
    kLcdTickMs = 5,
    kLcdClearTicks = 2,
};

typedef enum {
    kLcdInitPending,
    kLcdInitReady,
    kLcdInitFailed,
} LcdInitResult;

/**
 * @brief Send the next initialization operation to the PCF8574T.
 * @param address Seven-bit I2C address of the expander.
 * @param step Caller-owned progress counter, initially zero.
 * @param wait_ticks Caller-owned delay of kLcdTickMs ticks before the next step.
 * @return Pending, ready, or failed. Restart with step zero after a failure.
 * @note Call in main context. Continue only while the result is pending.
 */
LcdInitResult LcdInitAdvance(uint8_t address, uint8_t *step, uint8_t *wait_ticks);

/**
 * @brief Clear both rows and return the cursor to the first cell.
 * @param address Seven-bit I2C address of the expander.
 * @return True on success. Wait kLcdClearTicks before the next operation.
 */
bool LcdClear(uint8_t address);

/**
 * @brief Position the cursor at the first cell of the requested row.
 * @param address Seven-bit I2C address of the expander.
 * @param row Zero-based row number, 0 or 1.
 * @return True if the cursor command was sent successfully.
 */
bool LcdSetRow(uint8_t address, uint8_t row);

/**
 * @brief Write a character at the current cursor position and advance the cursor.
 * @param address Seven-bit I2C address of the expander.
 * @param character Display code to send.
 * @return True if both nibbles of the character were sent successfully.
 */
bool LcdWriteChar(uint8_t address, char character);

#endif  // PICNUSB_LCD_I2C_LCD_H_
