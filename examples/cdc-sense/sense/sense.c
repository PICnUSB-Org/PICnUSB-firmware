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
 * @file sense.c
 * @brief Parse and execute CDC Sense commands without dynamic allocation.
 */
#include "sense.h"

#include <stdbool.h>
#include <string.h>

#include "adc.h"
#include "status_led.h"

// Main-owned input. A bad byte or overflow discards the whole line.
static char line[24];
static uint8_t length;
static bool discard_line;

void SenseReset(void) {
    length = 0;
    discard_line = false;
}

/**
 * @brief Copy a fixed reply or append its final CRLF to a formatted value.
 * @return Bytes copied, excluding the source string terminator.
 */
static uint8_t ReplyText(uint8_t *reply, const char *text) {
    uint8_t count = (uint8_t)strlen(text);
    memcpy(reply, text, count);

    return count;
}

/**
 * @brief Append an ADC or RGB value without leading zeroes.
 * @return Pointer to the first unwritten reply byte.
 * @note The caller supplies space for up to four digits (values up to 1023).
 */
static uint8_t *AppendDecimal(uint8_t *out, uint16_t value) {
    uint16_t place = 1000;
    while (place > value && place > 1u) {
        place /= 10u;
    }

    do {
        *out++ = (uint8_t)('0' + value / place);
        value %= place;
        place /= 10u;
    } while (place != 0);

    return out;
}

/**
 * @brief Read one decimal RGB channel or brightness from a command argument.
 * @param text Start of the number.
 * @param value Updated only if a byte was parsed successfully.
 * @return The first character after the value, or NULL for invalid input.
 */
static const char *ParseByte(const char *text, uint8_t *value) {
    if (*text < '0' || *text > '9') {
        return NULL;
    }

    uint16_t number = 0;
    uint8_t digits = 0;
    do {
        number = number * 10u + (uint8_t)(*text++ - '0');
        if (++digits > 3u || number > 255u) {
            return NULL;
        }
    } while (*text >= '0' && *text <= '9');

    *value = (uint8_t)number;
    return text;
}

/**
 * @brief Validate a complete RGB triplet before updating the LED settings.
 * @return True if the color was accepted.
 */
static bool SetColor(const char *text) {
    BoardLedColor color;
    text = ParseByte(text, &color.red);
    if (text == NULL || *text != ',') {
        return false;
    }

    text = ParseByte(text + 1, &color.green);
    if (text == NULL || *text != ',') {
        return false;
    }

    text = ParseByte(text + 1, &color.blue);
    if (text == NULL || *text != '\0') {
        return false;
    }

    StatusLedSetColor(color);
    return true;
}

/**
 * @brief Report the latest complete ADC pair's selected channel.
 * @return Reply length, including CRLF.
 */
static uint8_t ReplyMeasurement(uint8_t *reply, bool light_requested) {
    uint16_t temperature;
    uint16_t light;
    if (!SenseAdcLatest(&light, &temperature)) {
        return ReplyText(reply, "WAIT adc\r\n");
    }

    uint8_t *end = AppendDecimal(reply, light_requested ? light : temperature);
    return (uint8_t)(end - reply) + ReplyText(end, "\r\n");
}

/**
 * @brief Format RGB channels, optionally followed by effect and brightness.
 * @return Reply length, including CRLF.
 */
static uint8_t ReplyColor(uint8_t *reply, StatusLedSettings settings, bool full) {
    uint8_t *end = AppendDecimal(reply, settings.color.red);
    *end++ = ',';
    end = AppendDecimal(end, settings.color.green);
    *end++ = ',';
    end = AppendDecimal(end, settings.color.blue);

    if (full) {
        end += ReplyText(end, settings.solid ? ",SOLID," : ",BREATHE,");
        end = AppendDecimal(end, settings.brightness);
    }

    return (uint8_t)(end - reply) + ReplyText(end, "\r\n");
}

/**
 * @brief Execute the normalized, NUL-terminated command in the line buffer.
 * @return Reply length, including CRLF.
 */
static uint8_t Execute(uint8_t *reply) {
    if (strcmp(line, "*idn?") == 0) {
        return ReplyText(reply, PICNUSB_IDN_REPLY);
    }

    bool light_requested = strcmp(line, "meas:light? 1") == 0;
    if (light_requested || strcmp(line, "meas:temp? 1") == 0) {
        return ReplyMeasurement(reply, light_requested);
    }

    bool full = strcmp(line, "rgb?") == 0;
    if (full || strcmp(line, "rgb:color?") == 0) {
        return ReplyColor(reply, StatusLedGetSettings(), full);
    }

    if (strcmp(line, "rgb:bri?") == 0) {
        uint8_t *end = AppendDecimal(reply, StatusLedGetSettings().brightness);
        return (uint8_t)(end - reply) + ReplyText(end, "\r\n");
    }

    if (strcmp(line, "rgb:effect?") == 0) {
        return ReplyText(reply, StatusLedGetSettings().solid ?
            "SOLID\r\n" : "BREATHE\r\n");
    }

    if (strncmp(line, "rgb:color ", 10) == 0 && SetColor(line + 10)) {
        return 0;
    }

    if (strncmp(line, "rgb:bri ", 8) == 0) {
        uint8_t brightness;
        const char *end = ParseByte(line + 8, &brightness);
        if (end != NULL && *end == '\0') {
            StatusLedSetBrightness(brightness);
            return 0;
        }
    }

    return ReplyText(reply, "ERR\r\n");
}

uint8_t SenseFeed(uint8_t value, uint8_t *reply) {
    if (value != '\r' && value != '\n') {
        if (length >= sizeof(line) - 1u || value < 32u || value > 126u) {
            discard_line = true;
        }

        if (!discard_line) {
            line[length++] = (char)(value >= 'A' && value <= 'Z' ?
                value + ('a' - 'A') : value);
        }

        return 0;
    }

    if (length == 0 && !discard_line) {
        return 0;
    }

    line[length] = '\0';
    uint8_t count = discard_line ? ReplyText(reply, "ERR\r\n") : Execute(reply);
    SenseReset();

    return count;
}
