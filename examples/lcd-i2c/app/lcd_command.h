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

#ifndef PICNUSB_LCD_I2C_LCD_COMMAND_H_
#define PICNUSB_LCD_I2C_LCD_COMMAND_H_

#include <stdint.h>

#include "lcd.h"

typedef enum {
    kLcdCommandPending,
    kLcdCommandInvalid,
    kLcdCommandIdentify,
    kLcdCommandLine1,
    kLcdCommandLine2,
} LcdCommand;

/**
 * @brief Discard any partial input from the current CDC session.
 */
void LcdCommandReset(void);

/**
 * @brief Feed one byte into the line parser.
 * @param byte Input byte from the current CDC session.
 * @param row Caller-owned buffer for exactly kLcdColumns characters.
 * @return Pending, invalid, identify, or the row selected by a completed command.
 * @note The buffer changes only for a valid row command. Call from main context.
 */
LcdCommand LcdCommandFeed(uint8_t byte, char row[kLcdColumns]);

/**
 * @brief Fill one row of the startup message, including alignment spaces.
 * @param row Zero-based row number, 0 or 1.
 * @param text Caller-owned output for kLcdColumns characters.
 */
void LcdStartupRow(uint8_t row, char text[kLcdColumns]);

#endif  // PICNUSB_LCD_I2C_LCD_COMMAND_H_
