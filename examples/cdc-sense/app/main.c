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
 * @brief Poll USB, sensors and the onboard LED for the CDC Sense example.
 */
#include <stdbool.h>
#include <stdint.h>
#include <xc.h>

#include "adc.h"
#include "board.h"
#include "sense.h"
#include "status_led.h"
#include "usb.h"
#include "usb_device_cdc.h"

// Main-owned copies; MLA owns its separate fixed-address endpoint buffers.
static uint8_t received[CDC_DATA_OUT_EP_SIZE];

static uint8_t received_length;

static uint8_t received_at;

// MLA retains this buffer until USBUSARTIsTxTrfReady() becomes true again.
static uint8_t reply[kSenseReplyCapacity];

// DTR comes from the terminal's SET_CONTROL_LINE_STATE request, not enumeration.
static bool port_open;

/**
 * @brief Discard parser state and bytes already copied from a previous session.
 */
static void ResetSession(void) {
    received_length = received_at = 0;
    SenseReset();
}

/**
 * @brief Dispatch MLA events while USBDeviceTasks() runs in main context.
 * @param event MLA lifecycle or control-request event.
 * @param data Optional event payload, forwarded for terminated CDC transfers.
 * @param size Payload length, forwarded to the CDC event handler.
 * @return True for every event, matching the MLA application callback contract.
 * @note Configuration initializes CDC endpoints; suspend/resume gates SOF-based
 * oscillator tuning. EP0 class requests are handled by the upstream CDC driver.
 */
bool USER_USB_CALLBACK_EVENT_HANDLER(USB_EVENT event, void *data, uint16_t size) {
    switch ((unsigned int)event) {
        case EVENT_CONFIGURED:
            port_open = false;
            ResetSession();
            StatusLedResetColor();
            CDCInitEP();
            break;

        case EVENT_EP0_REQUEST:
            // MLA copies wLength into line_coding: reject malformed lengths.
            if (SetupPkt.bRequest != SET_LINE_CODING || SetupPkt.wLength == 7) {
                USBCheckCDCRequest();
            }
            if (SetupPkt.bmRequestType == 0x21 &&
                SetupPkt.bRequest == SET_CONTROL_LINE_STATE &&
                SetupPkt.wIndex == CDC_COMM_INTF_ID && SetupPkt.wLength == 0) {
                bool opened = (SetupPkt.wValue & 1u) != 0;
                if (opened != port_open) {
                    port_open = opened;
                    ResetSession();
                }
            }
            break;

        case EVENT_SUSPEND:
            ACTCONbits.ACTEN = 0;
            ResetSession();
            break;

        case EVENT_RESUME:
            ACTCONbits.ACTEN = 1;
            break;

        case EVENT_TRANSFER_TERMINATED:
            USBCDCEventHandler(event, data, size);
            ResetSession();
            break;

        default:
            break;
    }

    return true;
}

/**
 * @brief Advance CDC transfers and execute complete commands when DTR is set.
 * @note Main context while USB is configured and awake. The static reply
 * remains owned by MLA until transmission completes.
 */
static void CdcTasks(void) {
    CDCTxService();
    if (!port_open) {
        // Drain OUT data from the closed terminal session.
        getsUSBUSART(received, sizeof(received));
        return;
    }

    if (!USBUSARTIsTxTrfReady()) {
        return;
    }

    if (received_at == received_length) {
        received_length = getsUSBUSART(received, sizeof(received));
        received_at = 0;
    }

    while (received_at < received_length) {
        uint8_t length = SenseFeed(received[received_at++], reply);
        if (length != 0) {
            putUSBUSART(reply, length);
            break;
        }
    }
    CDCTxService();
}

/**
 * @brief Start the PIC16F1455 and service the example in main context.
 * @note Timer2 supplies the RGB animation clock. USB is polled.
 */
void main(void) {
    BoardClockInit();

    // Release the two sensor inputs from any competing outputs.
    PWM2CON = 0;
    DACCON0 = 0;
    SenseAdcInit();
    StatusLedInit();

    ACTCONbits.ACTSRC = 1; // Tune from full-speed USB SOF.
    ACTCONbits.ACTEN = 1;
    USBDeviceInit();
    USBDeviceAttach();

    while (1) {
        SenseAdcTasks();
        USBDeviceTasks();
        bool configured = USBGetDeviceState() == CONFIGURED_STATE;
        bool suspended = USBIsDeviceSuspended();

        if (!configured) {
            port_open = false;
            ResetSession();
        } else if (!suspended) {
            CdcTasks();
        }

        StatusLedTasks(configured, suspended);
    }
}
