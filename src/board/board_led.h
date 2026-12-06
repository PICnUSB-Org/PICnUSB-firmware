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
 * @file board_led.h
 * @brief Drive the onboard pixel with 8-bit RGB channel values.
 */
#ifndef PICNUSB_BOARD_LED_H_
#define PICNUSB_BOARD_LED_H_

#include <stdint.h>

typedef struct {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
} BoardLedColor;

/**
 * @brief Initialize the onboard pixel on RA5 and latch black.
 * @note Call from main after BoardClockInit().
 */
void BoardLedInit(void);

/**
 * @brief Update the onboard pixel if its RGB values have changed.
 * @param color Channel values to display at full scale.
 * @note Main context. The driver owns the frame and retains no caller data.
 */
void BoardLedSet(BoardLedColor color);

#endif  // PICNUSB_BOARD_LED_H_
