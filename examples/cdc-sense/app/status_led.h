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
 * @file status_led.h
 * @brief USB status and host-controlled RGB output for pixel 0.
 */
#ifndef PICNUSB_CDC_SENSE_STATUS_LED_H_
#define PICNUSB_CDC_SENSE_STATUS_LED_H_

#include <stdbool.h>
#include <stdint.h>

#include "board_led.h"

typedef struct {
    BoardLedColor color;
    uint8_t brightness;
    bool solid;
} StatusLedSettings;

/**
 * @brief Initialize the WS2812 chain and start the breathing timer from black.
 * @note Call once in main context after BoardClockInit(). Starts Timer2.
 */
void StatusLedInit(void);

/**
 * @brief Restore green breathing and full solid brightness for a new configuration.
 * @note Call in main context, including from the polled configuration callback.
 * Rendering takes place in StatusLedTasks().
 */
void StatusLedResetColor(void);

/**
 * @brief Select solid output at the stored brightness.
 * @param color Unscaled RGB channels to store by value.
 * @note Main context while USB is configured and awake.
 */
void StatusLedSetColor(BoardLedColor color);

/**
 * @brief Store the brightness for solid output and refresh an active solid color.
 * @param brightness Linear scale from 0 (dark) to 255 (full channel values).
 * @note Main context. Breathing output uses its own fixed brightness ramp.
 */
void StatusLedSetBrightness(uint8_t brightness);

/**
 * @brief Read the settings visible to a configured, awake CDC client.
 * @return Unscaled color, stored solid brightness and whether solid is selected.
 * @note Main context. The breathing color for a configured client is green.
 */
StatusLedSettings StatusLedGetSettings(void);

/**
 * @brief Render a due frame for the current USB state and RGB settings.
 * @param configured Whether USB has a configuration.
 * @param suspended Whether USB is suspended.
 * @note Call from main after polling USB. The pixel breathes red before
 * configuration, breathes green by default once configured and goes dark in
 * suspend.
 */
void StatusLedTasks(bool configured, bool suspended);

#endif
