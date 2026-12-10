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
 * @file main.c
 * @brief Initialize the PICnUSB LCD example and poll its two services.
 */
#include "board.h"
#include "lcd_display.h"
#include "lcd_serial.h"

/**
 * @brief Run display and USB tasks cooperatively in the foreground.
 */
void main(void) {
    BoardClockInit();
    LcdDisplayInit();
    LcdSerialInit();

    for (;;) {
        LcdWriteEvent event = LcdDisplayTasks();
        LcdSerialTasks(event);
    }
}
