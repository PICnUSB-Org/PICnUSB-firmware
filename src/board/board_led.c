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
 * @file board_led.c
 * @brief Adapt the single onboard pixel to the PIC16-RGB driver.
 */
#include "board_led.h"

#include <ws2812.h>

void BoardLedInit(void) {
    Ws2812Init(kWs2812ChainMain, 1);
}

void BoardLedSet(BoardLedColor color) {
    Ws2812Color pixel = {color.red, color.green, color.blue};
    Ws2812SetPixel(kWs2812ChainMain, 0, pixel, 100);
    Ws2812ShowIfDirty(kWs2812ChainMain);
}
