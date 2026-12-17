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

"""Exercise the LCD skill without a serial device or the user's Codex home."""

import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

SOURCE = Path(__file__).resolve().parents[1] / "examples/lcd-i2c/skills/codex-lcd"
sys.path.insert(0, str(SOURCE / "scripts"))
import hooks
import install
import lcd
import worker


def event(name, **kwargs):
    return dict(hook_event_name=name, session_id="main", turn_id="first",
                model="gpt-6.3-astra", **kwargs)


class DisplayTest(unittest.TestCase):
    def test_layout(self):
        for elapsed in (0, 2, 60, 99999999):
            text = lcd.frame("gpt-6.3-astra", "Searching", elapsed)
            self.assertEqual(len(text), 31)
            self.assertTrue(text.startswith("GPT-6.3 Astra"))
            self.assertEqual(text[16:25], "Searching")
        self.assertNotEqual(lcd.frame("", "Testing", 0)[15], lcd.frame("", "Testing", 2)[15])
        self.assertEqual(len(lcd.frame("A" * 50, "Interrupted", 17, True)), 31)

    @patch("lcd.list_ports.comports")
    @patch("lcd.serial.Serial")
    def test_protocol(self, serial, ports):
        ports.return_value = []
        self.assertIsNone(lcd.update("test"))
        ports.return_value = [Mock(vid=9, pid=10), Mock(vid=1240, pid=10, device="COM99")]
        serial.side_effect = OSError("busy")
        self.assertIsNone(lcd.update("test"))
        serial.assert_called_once_with("COM99", 115200, timeout=0.45, write_timeout=0.3)
        serial.side_effect = None
        link = serial.return_value.__enter__.return_value
        link.readline.side_effect = [b"PICnUSB, MaxEELabs, 1.0.0\r\n"]
        self.assertIsNone(lcd.update("test"))
        link.write.assert_called_once_with(b"*IDN?\r\n")

        link.readline.side_effect = [lcd.IDENTITY, b"100", b"100"]
        self.assertEqual(lcd.update("hello"), "COM99")
        self.assertEqual(link.write.call_args.args[0],
                         b"LCD:SPEED 20\nLCD:PRINT hello\nLCD:SPEED 100\nLCD:SPEED?\n")
        link.readline.side_effect = [lcd.IDENTITY, b"40", b"40"]
        self.assertEqual(lcd.update("x" * 31), "COM99")
        self.assertGreater(link.timeout, 31 * 0.020)
        link.readline.side_effect = [lcd.IDENTITY, b"40", b"40"]
        self.assertEqual(lcd.update("tick", instant=True), "COM99")
        self.assertEqual(link.write.call_args.args[0],
                         b"LCD:SPEED 0\nLCD:PRINT tick\nLCD:SPEED 40\nLCD:SPEED?\n")
        self.assertEqual(link.timeout, 0.45)
        link.readline.side_effect = [lcd.IDENTITY, b"40", b"WAIT lcd", b"40"]
        self.assertIsNone(lcd.update("test"))
        for invalid in ("evil\nLCD:SPEED 0", "x" * 32, "\u2603"):
            with self.assertRaises(ValueError):
                lcd.update(invalid)


class IntegrationTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.home = Path(tmp.name) / "Codex Home"
        data = patch.object(hooks, "DATA", self.home / "codex-lcd")
        data.start()
        self.addCleanup(data.stop)

    def test_install_and_remove(self):
        self.home.mkdir()
        registry = self.home / "hooks.json"
        existing = {"description": "local", "hooks": {
            "Stop": [{"hooks": [{"type": "command", "command": "existing"}]}]}}
        registry.write_text(json.dumps(existing))
        install.install(self.home)
        install.install(self.home)
        config = json.loads(registry.read_text())
        self.assertEqual(len(config["hooks"]["Stop"]), 2)
        self.assertEqual(set(config["hooks"]), set(hooks.EVENTS))
        target = self.home / "skills/codex-lcd"
        self.assertEqual((target / "scripts/hooks.py").read_bytes(),
                         (SOURCE / "scripts/hooks.py").read_bytes())
        install.install(self.home, uninstall=True)
        self.assertEqual(json.loads(registry.read_text()), existing)
        self.assertFalse(target.exists())

    @patch("hooks.subprocess.Popen")
    @patch("lcd.update", return_value="COM99")
    def test_worker(self, update, spawn):
        hooks.handle(event("UserPromptSubmit", prompt="private prompt"))
        hooks.handle(event("PreToolUse", tool_name="Bash", tool_input={"command": "pytest"}))
        hooks.handle(event("Stop", last_assistant_message="private reply"))
        spawn.assert_called_once()
        worker.run(spawn.call_args.args[0][-1])
        self.assertIn("Done!", update.call_args.args[0])
        with hooks.state() as data:
            self.assertNotIn("private", json.dumps(data))
            self.assertNotIn("worker_until", data)
        worker.control("off")
        update.assert_called_with("")
        hooks.handle(event("UserPromptSubmit"))
        spawn.assert_called_once()
        worker.control("on")
        with hooks.state() as data:
            self.assertTrue(data["enabled"])

    @patch("worker.time.sleep")
    @patch("worker.time.monotonic", side_effect=range(10, 30))
    @patch("lcd.update", side_effect=["COM99", None, "COM99", "COM99", "COM99"])
    def test_refresh_speed(self, update, monotonic, sleep):
        with hooks.state() as data:
            data["worker"] = "test"
            hooks.transition(data, event("UserPromptSubmit"), worker.time.time())

        def advance(_):
            with hooks.state() as data:
                if update.call_count == 3:
                    hooks.transition(data, event("PreToolUse", tool_name="Edit"), worker.time.time())
                if update.call_count == 4:
                    hooks.transition(data, event("Stop"), worker.time.time())

        sleep.side_effect = advance
        worker.run("test")
        # Initial frame, clock tick, reconnect, new activity and final result.
        self.assertEqual([call.kwargs["instant"] for call in update.call_args_list],
                         [False, True, False, False, False])

    def test_progress(self):
        data = {"enabled": True}
        hooks.transition(data, event("UserPromptSubmit"), 1)
        for tool, cmd, expected in (("Bash", "pytest", "Testing"), ("Bash", "rg lcd", "Searching"),
                                    ("apply_patch", "", "Coding"), ("Bash", "cmake --build", "Building")):
            hooks.transition(data, event("PreToolUse", tool_name=tool, tool_input={"command": cmd}), 2)
            self.assertEqual(data["turn"]["activity"], expected)
        hooks.transition(data, event("PermissionRequest"), 3)
        self.assertEqual(data["turn"]["activity"], "Approval")
        hooks.transition(data, event("PostToolUse", tool_response={"exit_code": 1}), 4)
        hooks.transition(data, event("Stop"), 5)
        self.assertEqual(data["turn"]["activity"], "Check log")
        self.assertFalse(hooks.transition(data, event("PreToolUse"), 6))

    def test_latest_prompt_wins(self):
        data = {"enabled": True}
        hooks.transition(data, event("UserPromptSubmit"), 1)
        second = event("UserPromptSubmit")
        second["session_id"] = "other"
        hooks.transition(data, second, 2)
        self.assertFalse(hooks.transition(data, event("Stop"), 3))
        self.assertFalse(hooks.transition(data, event("UserPromptSubmit", agent_id="child"), 4))
        second["hook_event_name"] = "Interrupt"
        hooks.transition(data, second, 5)
        self.assertEqual(data["turn"]["activity"], "Interrupted")


if __name__ == "__main__":
    unittest.main()
