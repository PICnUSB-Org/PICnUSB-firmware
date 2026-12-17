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
    kLcdCommandPrint,
    kLcdCommandSpeed,
    kLcdCommandSpeedQuery,
} LcdCommand;

typedef struct {
    const char *text;
    uint8_t length;
    uint8_t interval_ms;
} LcdArguments;

/**
 * @brief Discard any partial input from the current CDC session.
 */
void LcdCommandReset(void);

/**
 * @brief Feed one byte into the line parser.
 * @param byte Input byte from the current CDC session.
 * @param args Caller-owned output. PRINT sets text and length, SPEED sets
 * interval_ms. Other results leave the arguments unchanged.
 * @return Pending until a nonempty line ends, then its command or invalid.
 * @note In main context, consume the parser-owned, unterminated text before
 * feeding another byte or resetting the parser.
 */
LcdCommand LcdCommandFeed(uint8_t byte, LcdArguments *args);

#endif  // PICNUSB_LCD_I2C_LCD_COMMAND_H_
