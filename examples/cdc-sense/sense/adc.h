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
 * @file adc.h
 * @brief Polled sampling of the board's light and temperature inputs.
 */
#ifndef PICNUSB_CDC_SENSE_ADC_H_
#define PICNUSB_CDC_SENSE_ADC_H_

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Set up AN7 and AN3, allow the sensor filters to settle and start ADC.
 * @note Call once from main after BoardClockInit().
 */
void SenseAdcInit(void);

/**
 * @brief Poll the ADC and publish each complete pair of sensor counts.
 * @note Call from main after SenseAdcInit(). Retains the previous pair until
 * both channels have completed their next conversions.
 */
void SenseAdcTasks(void);

/**
 * @brief Copy the latest complete ADC pair into caller-owned storage.
 * @param light Output for the raw light count on AN7 (pin 7).
 * @param temperature Output for the raw thermistor count on AN3 (pin 3).
 * @return True when a pair was copied. False leaves both outputs untouched.
 * @note Main context. The ADC retains neither pointer.
 */
bool SenseAdcLatest(uint16_t *light, uint16_t *temperature);

#endif  // PICNUSB_CDC_SENSE_ADC_H_
