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

"""Background renderer and user-facing controls for the Codex LCD skill."""

import argparse
import time

import hooks
import lcd


def run(token):
    """Coalesce rapid events and stop after the final frame or 30 idle minutes."""
    last = None
    displayed = None
    sent = 0
    retries = 0
    while True:
        now = time.time()
        with hooks.state() as data:
            if data.get("worker") != token:
                return
            turn = data.get("turn")
            if not turn or not (data["enabled"] or turn.get("wake_key")):
                data.pop("worker_until", None)
                return
            if data.get("worker_until", 0) < now + 2:
                data["worker_until"] = now + 5
            if not turn["final"] and now - turn["updated"] >= 1800:
                turn.update(activity="Timed out", final=True, updated=now)

        if turn.get("wake_key"):
            # The LCD acknowledges only after typing. A missing LCD still allows
            # the preference to be saved, just like the normal on command.
            lcd.update("Wake up, Neo...", interval=100)
            with hooks.state() as data:
                if data.get("worker") != token:
                    return
                # An explicit off or clear during playback cancels the wake.
                pending = data.get("turn", {})
                if pending.get("wake_key") == turn["wake_key"]:
                    data["enabled"] = True
                    # Retire only the wake prompt so its Stop cannot print Done!
                    if pending.pop("wake_key") == pending["key"]:
                        del data["turn"]
                        data.pop("worker_until", None)
                        return
            continue

        current = (turn["key"], turn["activity"], turn["model"], turn["final"])
        elapsed = time.monotonic() - sent
        if elapsed >= 2 or (current != last and elapsed >= 0.4):
            end = turn["updated"] if turn["final"] else now
            message = lcd.frame(turn["model"], turn["activity"], end - turn["start"],
                                turn["final"])
            # Include the typing time in the refresh period.
            last, sent = current, time.monotonic()
            # Only the clock and spinner change between identical status frames.
            success = lcd.update(message, instant=current == displayed)
            displayed = current if success else None
            if turn["final"]:
                retries += 1
                if success or retries >= 3:
                    with hooks.state() as data:
                        if data.get("worker") == token and data.get("turn") == turn:
                            data.pop("worker_until", None)
                            return
            else:
                retries = 0
        time.sleep(0.15)


def stop_rendering():
    """Wait briefly for an in-flight write before a manual display command."""
    deadline = time.monotonic() + 5
    while time.monotonic() < deadline:
        with hooks.state() as data:
            if data.get("worker_until", 0) <= time.time():
                return
        time.sleep(0.1)


def control(action):
    with hooks.state() as data:
        if action in ("on", "off"):
            data["enabled"] = action == "on"
        if action in ("off", "clear", "demo"):
            data.pop("turn", None)
        enabled = data["enabled"]

    if action in ("on", "status"):
        print("LCD status", "on" if enabled else "off")
        if action == "status":
            print(lcd.update() or "LCD unavailable or busy")
        return

    stop_rendering()
    if action == "demo":
        start = time.monotonic()
        for index, label in enumerate(("Thinking", "Reading", "Coding", "Testing", "Done!")):
            if index:
                time.sleep(max(0, start + index * 2 - time.monotonic()))
            with hooks.state() as data:
                if data.get("turn") or data["enabled"] != enabled:
                    return
            port = lcd.update(lcd.frame("Codex Demo", label, index * 2, label == "Done!"))
            if not port:
                break
    else:
        port = lcd.update("")
    if action == "off":
        print("LCD status off")
    print(f"Display updated on {port}" if port else "LCD unavailable or busy")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("action", nargs="?", choices=("on", "off", "status", "clear", "demo"))
    parser.add_argument("--render", help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.render:
        run(args.render)
    else:
        control(args.action or "status")
