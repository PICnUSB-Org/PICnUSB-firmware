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
 * @file lcd_command.c
 * @brief Parse one CDC command line and prepare fixed-width LCD rows.
 */
#include "lcd_command.h"

#include <stdbool.h>

// "LCD:LINE1 ", followed by up to one row of printable ASCII.
enum { kTextOffset = 10, kCommandCapacity = kTextOffset + kLcdColumns };

// The parser owns the input until a terminator or a session reset.
static char command[kCommandCapacity];
static uint8_t length;
static bool discard;

void LcdCommandReset(void) {
    length = 0;
    discard = false;
}

/**
 * @brief Compare a command prefix using ASCII case folding.
 * @param prefix Uppercase NUL-terminated command name.
 * @return True on a match. The caller checks the available input length.
 */
static bool MatchesPrefix(const char *prefix) {
    for (uint8_t i = 0; prefix[i] != '\0'; ++i) {
        char letter = command[i];
        if (letter >= 'a' && letter <= 'z') {
            letter -= 'a' - 'A';
        }
        if (letter != prefix[i]) {
            return false;
        }
    }
    return true;
}

/**
 * @brief Copy text into a caller-owned row and pad unused cells with spaces.
 * @note count is at most kLcdColumns.
 */
static void FillRow(char row[kLcdColumns], const char *text, uint8_t count) {
    for (uint8_t i = 0; i < kLcdColumns; ++i) {
        row[i] = i < count ? text[i] : ' ';
    }
}

void LcdStartupRow(uint8_t row, char text[kLcdColumns]) {
    if (row == 0) {
        FillRow(text, "MaxEELabs", sizeof("MaxEELabs") - 1);
    } else {
        FillRow(text, "         PINnUSB", kLcdColumns);
    }
}

/**
 * @brief Validate a complete printable command before updating the output row.
 * @return The recognized command or kLcdCommandInvalid.
 */
static LcdCommand Parse(char row[kLcdColumns]) {
    if (length == 5 && MatchesPrefix("*IDN?")) {
        return kLcdCommandIdentify;
    }
    if (length < kTextOffset - 1 || !MatchesPrefix("LCD:LINE") ||
        (command[8] != '1' && command[8] != '2') ||
        (length >= kTextOffset && command[9] != ' ')) {
        return kLcdCommandInvalid;
    }

    uint8_t count = length >= kTextOffset ? length - kTextOffset : 0;
    FillRow(row, command + kTextOffset, count);
    return command[8] == '1' ? kLcdCommandLine1 : kLcdCommandLine2;
}

LcdCommand LcdCommandFeed(uint8_t byte, char row[kLcdColumns]) {
    if (byte != '\r' && byte != '\n') {
        if (byte < ' ' || byte > '~' || length == sizeof(command)) {
            discard = true;
        }
        if (!discard) {
            command[length++] = (char)byte;
        }
        return kLcdCommandPending;
    }

    LcdCommand result = kLcdCommandPending;
    if (discard) {
        result = kLcdCommandInvalid;
    } else if (length != 0) {
        result = Parse(row);
    }

    LcdCommandReset();
    return result;
}
