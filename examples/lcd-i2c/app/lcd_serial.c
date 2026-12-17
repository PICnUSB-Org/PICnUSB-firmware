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
 * @file lcd_serial.c
 * @brief Own the USB session, CDC packet buffers, and command dispatch.
 */
#include "lcd_serial.h"

#include <stdbool.h>
#include <stdint.h>

#include <xc.h>

#include "lcd_command.h"
#include "usb.h"
#include "usb_device_cdc.h"

// CDC configuration and DTR changes invalidate application session state.
static bool port_open;
static bool report_write_failure;

// Main owns the current packet copy and its unconsumed bytes.
static uint8_t received[CDC_DATA_OUT_EP_SIZE];
static uint8_t received_length;
static uint8_t received_at;

// MLA retains this buffer until USBUSARTIsTxTrfReady() becomes true.
static uint8_t reply[CDC_DATA_IN_EP_SIZE];
static uint8_t reply_length;

// The interval persists across USB sessions and display recovery.
static uint8_t interval_ms = 40;

// Dispatch consumes borrowed print text before the parser receives another byte.
static LcdArguments arguments;

/**
 * @brief Drop partial commands, queued replies, and ownership of a print result.
 * @note An accepted LCD write may finish after the USB session closes.
 */
static void ResetSession(void) {
    received_length = received_at = 0;
    reply_length = 0;
    report_write_failure = false;
    LcdCommandReset();
}

/**
 * @brief Validate CDC control requests and track the terminal's DTR state.
 */
static void HandleControlRequest(void) {
    // MLA copies wLength bytes into its seven-byte line coding record.
    if (SetupPkt.bRequest != SET_LINE_CODING || SetupPkt.wLength == 7) {
        USBCheckCDCRequest();
    }

    if (SetupPkt.bmRequestType != 0x21 ||
        SetupPkt.bRequest != SET_CONTROL_LINE_STATE ||
        SetupPkt.wIndex != CDC_COMM_INTF_ID || SetupPkt.wLength != 0) {
        return;
    }

    bool opened = (SetupPkt.wValue & 1u) != 0;
    if (opened != port_open) {
        port_open = opened;
        ResetSession();
    }
}

/**
 * @brief Dispatch MLA endpoint and lifecycle events for the LCD example.
 * @param event USB lifecycle or control-request event.
 * @param data Optional event payload, forwarded for terminated transfers.
 * @param size Payload size, forwarded for terminated transfers.
 * @return True for every event, as required by the MLA callback contract.
 * @note Main context while USBDeviceTasks() is polling.
 */
bool USER_USB_CALLBACK_EVENT_HANDLER(USB_EVENT event, void *data, uint16_t size) {
    switch ((unsigned int)event) {
        case EVENT_CONFIGURED:
            port_open = false;
            ResetSession();
            CDCInitEP();
            break;

        case EVENT_EP0_REQUEST:
            HandleControlRequest();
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
 * @brief Copy an internal response for the next CDC IN transfer.
 * @param text NUL-terminated reply of at most CDC_DATA_IN_EP_SIZE bytes.
 * @note Call only while MLA has released the transmit buffer.
 */
static void QueueReply(const char *text) {
    reply_length = 0;
    while (*text != '\0') {
        reply[reply_length++] = (uint8_t)*text++;
    }
}

/**
 * @brief Format the current interval into the released CDC transmit buffer.
 * @note Call only after MLA releases the previous transmission.
 */
static void QueueSpeed(void) {
    if (interval_ms == 100) {
        QueueReply("100\r\n");
        return;
    }

    reply_length = 0;
    if (interval_ms >= 10) {
        reply[reply_length++] = '0' + interval_ms / 10;
    }
    reply[reply_length++] = '0' + interval_ms % 10;
    reply[reply_length++] = '\r';
    reply[reply_length++] = '\n';
}

/**
 * @brief Route a complete command to the display or the reply queue.
 * @param command Result of a completed parser operation.
 */
static void DispatchCommand(LcdCommand command) {
    switch (command) {
        case kLcdCommandIdentify:
            QueueReply("PICnUSB LCD, MaxEELabs, 1.0.0\r\n");
            break;

        case kLcdCommandInvalid:
            QueueReply("ERR\r\n");
            break;

        case kLcdCommandSpeed:
            interval_ms = arguments.interval_ms;
            break;

        case kLcdCommandSpeedQuery:
            QueueSpeed();
            break;

        case kLcdCommandPrint:
            report_write_failure = LcdDisplaySubmit(
                arguments.text, arguments.length, interval_ms);
            if (!report_write_failure) {
                QueueReply("WAIT lcd\r\n");
            }
            break;

        case kLcdCommandPending:
            break;
    }
}

/**
 * @brief Consume the next complete command, preserving unread packet bytes.
 */
static void ReceiveCommand(void) {
    if (received_at == received_length) {
        received_length = getsUSBUSART(received, sizeof(received));
        received_at = 0;
    }

    while (received_at < received_length) {
        LcdCommand command = LcdCommandFeed(received[received_at++], &arguments);
        if (command != kLcdCommandPending) {
            DispatchCommand(command);
            return;
        }
    }
}

void LcdSerialInit(void) {
    // Tune the oscillator from full-speed USB start-of-frame packets.
    ACTCONbits.ACTSRC = 1;
    ACTCONbits.ACTEN = 1;
    USBDeviceInit();
    USBDeviceAttach();
}

void LcdSerialTasks(LcdWriteEvent event) {
    USBDeviceTasks();
    if (USBGetDeviceState() != CONFIGURED_STATE) {
        port_open = false;
        ResetSession();
        return;
    }
    if (USBIsDeviceSuspended()) {
        return;
    }

    CDCTxService();
    if (!port_open) {
        // Drain OUT data belonging to a closed terminal session.
        (void)getsUSBUSART(received, sizeof(received));
        return;
    }
    if (!USBUSARTIsTxTrfReady()) {
        return;
    }

    if (event != kLcdNoWriteEvent) {
        if (event == kLcdWriteFailed && report_write_failure) {
            QueueReply("WAIT lcd\r\n");
        }
        report_write_failure = false;
    }

    if (reply_length != 0) {
        putUSBUSART(reply, reply_length);
        reply_length = 0;
        CDCTxService();
        return;
    }

    if (LcdDisplayIsWriting()) {
        return;
    }

    ReceiveCommand();
}
