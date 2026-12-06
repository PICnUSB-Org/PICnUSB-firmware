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
 * @file cdc_sense_test.c
 * @brief Test the CDC Sense command stream and RGB lifecycle on a host.
 */
#include <assert.h>
#include <string.h>

#include "adc.h"
#include "sense.h"
#include "status_led.h"
#include "xc.h"

MockIntcon INTCONbits;
MockPie1 PIE1bits;
MockPie2 PIE2bits;
MockPir1 PIR1bits;
uint8_t T2CON, TMR2, PR2;

void StatusLedInterrupt(void);

static BoardLedColor pixel;
static bool adc_ready = true;
static uint16_t light_count = 512;
static uint16_t temperature_count = 768;

void BoardLedInit(void) {
    pixel = (BoardLedColor){0, 0, 0};
}

void BoardLedSet(BoardLedColor color) {
    pixel = color;
}

bool SenseAdcLatest(uint16_t *light, uint16_t *temperature) {
    if (!adc_ready) {
        return false;
    }

    *light = light_count;
    *temperature = temperature_count;
    return true;
}

/**
 * @brief Check the aggregate reply to an arbitrary stream fragment.
 * @param bytes ASCII bytes to feed into the current session.
 * @param expected Expected output, including any CRLF. Empty means silent.
 */
static void ExpectReply(const char *bytes, const char *expected) {
    uint8_t data[kSenseReplyCapacity + 2];
    while (*bytes) {
        memset(data, 0xa5, sizeof(data));
        uint8_t length = SenseFeed((uint8_t)*bytes++, data + 1);
        assert(data[0] == 0xa5);
        assert(data[sizeof(data) - 1] == 0xa5);
        assert(length <= strlen(expected));
        assert(memcmp(data + 1, expected, length) == 0);
        expected += length;
    }

    assert(*expected == '\0');
}

static void ExpectPixel(uint8_t red, uint8_t green, uint8_t blue) {
    assert(pixel.red == red);
    assert(pixel.green == green);
    assert(pixel.blue == blue);
}

static void Tick(bool configured, unsigned int milliseconds) {
    while (milliseconds-- != 0) {
        PIR1bits.TMR2IF = 1;
        StatusLedInterrupt();
        StatusLedTasks(configured, false);
    }
}

static void TestMeasurements(void) {
    ExpectReply("*iDn?\r\n", "PICnUSB, MaxEELabs, 1.0.0\r\n");
    ExpectReply("MEAS:LI", "");
    ExpectReply("GHT? 1\r\nMEAS:TEMP? 1\n", "512\r\n768\r\n");
    light_count = 0;
    temperature_count = 1023;
    ExpectReply("MEAS:LIGHT? 1\nMEAS:TEMP? 1\n", "0\r\n1023\r\n");
    adc_ready = false;
    ExpectReply("MEAS:LIGHT? 1\nMEAS:TEMP? 1\n", "WAIT adc\r\nWAIT adc\r\n");
}

static void TestStatusAndRgb(void) {
    StatusLedTasks(false, false);
    Tick(false, 2048);
    ExpectPixel(80, 0, 0);

    StatusLedResetColor();
    StatusLedTasks(true, false);
    Tick(true, 2048);
    ExpectPixel(0, 80, 0);
    Tick(true, 4096);
    ExpectPixel(0, 80, 0);
    ExpectReply("RGB?\n", "0,255,0,BREATHE,255\r\n");

    ExpectReply("RGB:BRI 128\nRGB:BRI?\n", "128\r\n");
    StatusLedTasks(true, false);
    ExpectPixel(0, 80, 0);

    ExpectReply("RGB:COLOR 255,128,255\r\nRGB:COLOR?\n", "255,128,255\r\n");
    StatusLedTasks(true, false);
    ExpectPixel(128, 64, 128);
    ExpectReply("RGB:EFFECT?\n", "SOLID\r\n");

    SenseReset();
    ExpectReply("RGB?\n", "255,128,255,SOLID,128\r\n");
    StatusLedTasks(true, true);
    ExpectPixel(0, 0, 0);
    StatusLedTasks(true, false);
    ExpectPixel(128, 64, 128);

    ExpectReply("RGB:BRI 0\n", "");
    StatusLedTasks(true, false);
    ExpectPixel(0, 0, 0);
    ExpectReply("RGB:EFFECT?\nRGB:BRI 255\n", "SOLID\r\n");
    StatusLedTasks(true, false);
    ExpectPixel(255, 128, 255);

    StatusLedTasks(false, false);
    Tick(false, 2048);
    ExpectPixel(80, 0, 0);
    StatusLedTasks(true, false);
    ExpectReply("RGB?\n", "0,255,0,BREATHE,255\r\n");
    ExpectReply("RGB:COLOR 10,20,30\n", "");
    StatusLedResetColor();
    StatusLedTasks(true, false);
    ExpectReply("RGB?\n", "0,255,0,BREATHE,255\r\n");
}

static void TestRejectedCommands(void) {
    ExpectReply("SENSE?\n*IDN?\n", "ERR\r\nPICnUSB, MaxEELabs, 1.0.0\r\n");
    ExpectReply("RGB:COLOR 1,2,3\nRGB:BRI 42\n", "");
    ExpectReply("RGB:BRI 256\nRGB:BRI -1\nRGB:COLOR 255,256,255\n",
                "ERR\r\nERR\r\nERR\r\n");
    ExpectReply("RGB:COLOR 1,,3\nRGB:COLOR 1,2,3\t\n", "ERR\r\nERR\r\n");
    ExpectReply("MEAS:TEMP? 0\nRGB:BRIGHTNESS?\nEFFECT?\n", "ERR\r\nERR\r\nERR\r\n");
    ExpectReply("xxxxxxxxxxxxxxxxxxxxxxxxRGB:BRI 1\n", "ERR\r\n");
    ExpectReply("RGB:BRI ", "");
    SenseReset();
    ExpectReply("1\nRGB?\n", "ERR\r\n1,2,3,SOLID,42\r\n");
}

int main(void) {
    StatusLedInit();
    TestMeasurements();
    TestStatusAndRgb();
    TestRejectedCommands();

    return 0;
}
