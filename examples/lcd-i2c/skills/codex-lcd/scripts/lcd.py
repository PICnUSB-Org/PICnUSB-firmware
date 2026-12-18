# Copyright 2026 Maxim Pavlov (MaxEELabs)
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# SPDX-License-Identifier: Apache-2.0

"""PICnUSB LCD discovery, 16x2 layout and short, verified transactions."""

import re
import time

import serial
from serial.tools import list_ports

IDENTITY = b"PICnUSB LCD, MaxEELabs, 1.0.0"
TYPE_INTERVAL_MS = 20


def model_label(slug):
    label = re.sub(r"[^a-zA-Z0-9._ -]", "", slug or "").strip()
    label = re.sub(r"^gpt-", "GPT-", label, flags=re.I)
    label = label.replace("-astra", " Astra").replace("-codex", " Codex")
    return (label or "Codex")[:14]


def frame(model, activity, seconds, final=False):
    """Leave column 16 of row two available for the hardware cursor."""
    seconds = max(0, int(seconds))
    minutes, sec = divmod(seconds, 60)
    clock = f"{minutes:02}:{sec:02}" if minutes < 100 else f"{min(minutes // 60, 9999)}h"
    marker = "|/-\\"[(seconds // 2) % 4]
    if final:
        marker = {"Interrupted": "!", "Check log": "!", "Timed out": "!"}.get(activity, "+")
    elif activity == "Approval":
        marker = "?"
    return f"{model_label(model):15}{marker}{activity[:9]:9} {clock:>5}"


def update(message=None, *, instant=False, interval=TYPE_INTERVAL_MS):
    """Return the verified port, or None if absent, busy or unresponsive."""
    if message is not None and (len(message) > 31 or not message.isascii()
                                or (message and not message.isprintable())):
        raise ValueError("Expected up to 31 printable ASCII characters")
    try:
        ports = list_ports.comports()
    except OSError:
        return None

    for port in ports:
        if (port.vid, port.pid) != (0x04D8, 0x000A):
            continue
        try:
            with serial.Serial(port.device, 115200, timeout=0.45, write_timeout=0.3) as link:
                # Opening the port asserts DTR and starts a fresh CDC session.
                time.sleep(0.04)
                link.write(b"*IDN?\r\n")
                if link.readline().strip() != IDENTITY:
                    continue
                if message is None:
                    return port.device

                link.write(b"LCD:SPEED?\r\n")
                speed = link.readline().strip()
                if not speed.isdigit() or len(speed) > 3 or int(speed) > 100:
                    return None

                # The firmware processes the speed query only after typing.
                # Keep DTR asserted until it confirms the original speed.
                if instant:
                    interval = 0
                link.timeout = 0.45 + len(message) * interval / 1000
                packet = (f"LCD:SPEED {interval}\nLCD:PRINT {message}".encode("ascii")
                          + b"\nLCD:SPEED " + speed + b"\nLCD:SPEED?\n")
                link.write(packet)
                reply = link.readline().strip()
                if reply in (b"ERR", b"WAIT lcd"):
                    link.readline()
                    return None
                return port.device if reply == speed else None
        except (OSError, serial.SerialException):
            continue
    return None
