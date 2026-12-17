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

#ifndef PICNUSB_LCD_I2C_LCD_DISPLAY_H_
#define PICNUSB_LCD_I2C_LCD_DISPLAY_H_

#include <stdbool.h>
#include <stdint.h>

#include "lcd.h"

typedef enum {
    kLcdNoWriteEvent,
    kLcdWriteComplete,
    kLcdWriteFailed,
} LcdWriteEvent;

/**
 * @brief Initialize the indicator and the display's polling timer.
 * @note Call once after BoardClockInit(), before the main loop.
 */
void LcdDisplayInit(void);

/**
 * @brief Advance display discovery, initialization, printing, or the LED.
 * @return Completion or failure of a submitted message, once per write.
 * @note Main context. Each call does at most one probe or LCD byte.
 */
LcdWriteEvent LcdDisplayTasks(void);

/**
 * @brief Clear the screen and type a message from the first cell.
 * @param text Caller-owned bytes, copied before returning.
 * @param length Up to kLcdMaxText bytes. Zero clears the display.
 * @param interval_ms Requested character spacing, 0 to 100 ms. Zero skips pacing.
 * @return True when accepted. A false result leaves the display state intact.
 */
bool LcdDisplaySubmit(const char *text, uint8_t length, uint8_t interval_ms);

/**
 * @brief Check whether a submitted message is still in progress.
 * @return True through clearing, typing and final cursor positioning.
 */
bool LcdDisplayIsWriting(void);

#endif  // PICNUSB_LCD_I2C_LCD_DISPLAY_H_
