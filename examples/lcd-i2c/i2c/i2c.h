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

#ifndef PICNUSB_LCD_I2C_I2C_H_
#define PICNUSB_LCD_I2C_I2C_H_

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Initialize or restore the MSSP and its digital I2C pins.
 * @note External pull-ups are required. Call from main context.
 */
void I2cInit(void);

/**
 * @brief Check whether an I2C device acknowledges a write address.
 * @param address Seven-bit I2C address.
 * @return True if the address was acknowledged and STOP completed.
 */
bool I2cProbe(uint8_t address);

/**
 * @brief Send one byte to the I2C device.
 * @param address Seven-bit I2C address.
 * @param value Data byte to write.
 * @return True if the device acknowledged the write and STOP completed.
 */
bool I2cWriteByte(uint8_t address, uint8_t value);

#endif  // PICNUSB_LCD_I2C_I2C_H_
