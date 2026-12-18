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

"""Reduce Codex events to local, non-sensitive display state."""

import json
import os
from pathlib import Path
import re
import sqlite3
import subprocess
import sys
import time
import uuid
from contextlib import contextmanager

HOME = Path(os.environ.get("CODEX_HOME") or Path.home() / ".codex").resolve()
DATA = HOME / "codex-lcd"
EVENTS = ("UserPromptSubmit", "PreToolUse", "PostToolUse", "PermissionRequest",
          "Stop", "Interrupt")


@contextmanager
def state():
    """Serialize short state transitions. Never wait for hardware in a hook."""
    DATA.mkdir(parents=True, exist_ok=True)
    db = sqlite3.connect(DATA / "status.sqlite", timeout=0.4)
    try:
        db.execute("BEGIN IMMEDIATE")
        db.execute("CREATE TABLE IF NOT EXISTS status (id INTEGER PRIMARY KEY, data TEXT)")
        row = db.execute("SELECT data FROM status WHERE id=1").fetchone()
        data = json.loads(row[0]) if row else {"enabled": True}
        yield data
        encoded = json.dumps(data)
        if not row or encoded != row[0]:
            db.execute("REPLACE INTO status VALUES (1, ?)", (encoded,))
        db.commit()
    finally:
        db.close()


def activity(event):
    tool = event.get("tool_name", "").lower()
    if tool in ("edit", "write", "apply_patch"):
        return "Coding"
    if tool in ("update_plan", "request_user_input"):
        return "Planning"
    if tool in ("bash", "shell", "exec_command"):
        args = event.get("tool_input") or {}
        command = str(args.get("command") or args.get("cmd") or "").lower()
        for pattern, label in (
            (r"\b(pytest|ctest|unittest|test|tests|check)\b", "Testing"),
            (r"\b(build|make|ninja|compile|gcc)\b", "Building"),
            (r"\bgit\s+(diff|status|log)\b", "Reviewing"),
            (r"\b(gdb|lldb|debug)\b", "Debugging"),
            (r"\b(rg|grep|find|select-string)\b", "Searching"),
            (r"\b(cat|ls|head|tail|get-content|get-childitem)\b", "Reading"),
        ):
            if re.search(pattern, command):
                return label
        return "Running"
    if "search" in tool:
        return "Searching"
    if "read" in tool or "view" in tool:
        return "Reading"
    return "Working"


def transition(data, event, now):
    """Only the latest root prompt can claim the shared display."""
    name = event.get("hook_event_name")
    key = [event.get("session_id"), event.get("turn_id")]
    if not all(key) or name not in EVENTS or event.get("agent_id"):
        return False

    turn = data.get("turn", {})
    # Remember which prompt owns the greeting if another arrives during typing.
    wake_key = turn.get("wake_key")
    if not data["enabled"] and not wake_key:
        if (name != "UserPromptSubmit" or
                (event.get("prompt") or "").strip().casefold() != "enter the matrix"):
            return False
        wake_key = key

    if name == "UserPromptSubmit":
        turn = data["turn"] = dict(key=key, start=now, final=False, model="",
                                   activity="Planning" if event.get("permission_mode") == "plan"
                                   else "Thinking")
        if wake_key:
            turn["wake_key"] = wake_key
    elif turn.get("key") != key or turn["final"]:
        return False
    elif name == "PermissionRequest":
        turn["activity"] = "Approval"
    elif name == "PreToolUse":
        turn["activity"] = activity(event)
    elif name == "PostToolUse":
        result = event.get("tool_response")
        code = result.get("exit_code") if isinstance(result, dict) else None
        failed = isinstance(result, dict) and result.get("isError") is True
        label = activity(event)
        if failed or (isinstance(code, int) and code != 0):
            turn["activity"] = "Debugging"
            turn["issue"] = label
        else:
            turn["activity"] = "Thinking"
            if code == 0:
                if label == turn.get("issue"):
                    turn.pop("issue")
                if label in ("Testing", "Building"):
                    turn["activity"] = "Exit 0"
    else:
        turn["final"] = True
        turn["activity"] = "Interrupted" if name == "Interrupt" else (
            "Check log" if turn.get("issue") else "Done!")

    if event.get("model"):
        turn["model"] = event["model"][:96]
    turn["updated"] = now
    return True


def handle(event):
    with state() as data:
        if not transition(data, event, time.time()):
            return
        if data.get("worker_until", 0) > time.time():
            return

        # No shell, project imports, inherited hook pipes or visible console.
        options = {"creationflags": subprocess.CREATE_NO_WINDOW} if os.name == "nt" else {
            "start_new_session": True}
        token = uuid.uuid4().hex
        subprocess.Popen([sys.executable, "-E", "-B", str(Path(__file__).with_name("worker.py")),
                          "--render", token], cwd=DATA, env=dict(os.environ, CODEX_HOME=str(HOME)),
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                         stderr=subprocess.DEVNULL, **options)
        data["worker"] = token
        data["worker_until"] = time.time() + 5


if __name__ == "__main__":
    try:
        handle(json.load(sys.stdin.buffer))
    except Exception:
        # The optional display must never interrupt a Codex turn.
        pass
    print("{}")
