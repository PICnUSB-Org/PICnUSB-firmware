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
 * @file xc.h
 * @brief Register declarations for exercising the real status LED on a host.
 */
#ifndef PICNUSB_TEST_XC_H_
#define PICNUSB_TEST_XC_H_

#include <stdint.h>

#define __interrupt()

typedef struct { uint8_t GIE, PEIE; } MockIntcon;
typedef struct { uint8_t TMR2IE; } MockPie1;
typedef struct { uint8_t USBIE; } MockPie2;
typedef struct { uint8_t TMR2IF; } MockPir1;

extern MockIntcon INTCONbits;
extern MockPie1 PIE1bits;
extern MockPie2 PIE2bits;
extern MockPir1 PIR1bits;
extern uint8_t T2CON, TMR2, PR2;

#endif  // PICNUSB_TEST_XC_H_
