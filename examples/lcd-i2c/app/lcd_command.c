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
 * @brief Validate CDC print and timing commands before dispatch.
 */
#include "lcd_command.h"

#include <stdbool.h>

// PRINT and SPEED have the same separator position.
enum { kTextOffset = 10, kCommandCapacity = kTextOffset + kLcdMaxText };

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
 * @brief Commit the decimal interval only after validating every digit.
 * @param args Caller-owned output, unchanged on invalid input.
 * @return Speed for 0 through 100 ms, otherwise invalid.
 */
static LcdCommand ParseSpeed(LcdArguments *args) {
    uint16_t value = 0;
    for (uint8_t i = kTextOffset; i < length; ++i) {
        if (command[i] < '0' || command[i] > '9') {
            return kLcdCommandInvalid;
        }

        value = value * 10u + (command[i] - '0');
        if (value > 100) {
            return kLcdCommandInvalid;
        }
    }

    args->interval_ms = (uint8_t)value;
    return kLcdCommandSpeed;
}

/**
 * @brief Validate a complete printable command before exposing its arguments.
 * @return The recognized command or kLcdCommandInvalid.
 */
static LcdCommand Parse(LcdArguments *args) {
    if (length == 5 && MatchesPrefix("*IDN?")) {
        return kLcdCommandIdentify;
    }
    if (length == kTextOffset && MatchesPrefix("LCD:SPEED?")) {
        return kLcdCommandSpeedQuery;
    }

    if (length < kTextOffset - 1 ||
        (length >= kTextOffset && command[kTextOffset - 1] != ' ')) {
        return kLcdCommandInvalid;
    }

    if (length > kTextOffset && MatchesPrefix("LCD:SPEED")) {
        return ParseSpeed(args);
    }
    if (!MatchesPrefix("LCD:PRINT")) {
        return kLcdCommandInvalid;
    }

    args->text = command + kTextOffset;
    args->length = length > kTextOffset ? length - kTextOffset : 0;
    return kLcdCommandPrint;
}

LcdCommand LcdCommandFeed(uint8_t byte, LcdArguments *args) {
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
        result = Parse(args);
    }

    LcdCommandReset();
    return result;
}
