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
 * @file sense.h
 * @brief Bounded CDC Sense line protocol for identification, sensors and RGB.
 */
#ifndef PICNUSB_CDC_SENSE_H_
#define PICNUSB_CDC_SENSE_H_

#include <stdint.h>

// The longest reply is the identification string, including CRLF.
#define PICNUSB_IDN_REPLY "PICnUSB, MaxEELabs, 1.0.0\r\n"
enum { kSenseReplyCapacity = sizeof(PICNUSB_IDN_REPLY) - 1u };

/**
 * @brief Discard a partial command at a CDC session boundary.
 * @note Main context only. RGB settings belong to the USB configuration.
 */
void SenseReset(void);

/**
 * @brief Consume an ASCII byte and execute a CR- or LF-terminated command.
 * @param value Received byte, copied into module-owned storage as needed.
 * @param reply Caller-owned buffer of at least kSenseReplyCapacity bytes.
 * @return Reply length, or zero for a partial line, an empty line or a
 * successful write. Replies end in CRLF and have no NUL terminator.
 * Invalid or overlong lines return ERR.
 * @note Main context on a configured, awake device. Retains no caller buffers.
 */
uint8_t SenseFeed(uint8_t value, uint8_t *reply);

#endif
