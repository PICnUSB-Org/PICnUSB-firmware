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

"""Install or remove the user-scoped Codex LCD skill and its six hooks."""

import argparse
import importlib.metadata
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
import hooks

SOURCE = Path(__file__).resolve().parents[1]
FILES = ("SKILL.md", "agents/openai.yaml", "requirements.txt", "scripts/hooks.py",
         "scripts/worker.py", "scripts/lcd.py", "scripts/install.py")


def write(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as tmp:
        tmp.write(content)
    os.replace(tmp.name, path)


def save(path, data):
    write(path, (json.dumps(data, indent=2, ensure_ascii=False) + "\n").encode())


def command_for(target):
    args = [sys.executable, "-E", "-B", str(target / "scripts/hooks.py")]
    if os.name == "nt":
        return subprocess.list2cmdline(args)
    return shlex.join(args)


def configure(config, previous, command):
    """Match only the exact command previously registered by this installer."""
    groups = config.setdefault("hooks", {})
    for event in hooks.EVENTS:
        entries = groups.setdefault(event, [])
        for entry in entries[:]:
            handlers = entry["hooks"]
            if previous:
                keep = [h for h in handlers if h.get("command") != previous]
                if keep != handlers:
                    if keep:
                        entry["hooks"] = keep
                    else:
                        entries.remove(entry)
        if command:
            entries.append({"hooks": [{"type": "command", "command": command, "timeout": 2}]})
        elif not entries:
            del groups[event]


def dependencies():
    try:
        if importlib.metadata.version("pyserial") == "3.5":
            return
    except importlib.metadata.PackageNotFoundError:
        pass
    subprocess.run([sys.executable, "-m", "pip", "install", "-r",
                    str(SOURCE / "requirements.txt")], check=True)


def install(home, uninstall=False):
    target = home / "skills/codex-lcd"
    registry = home / "hooks.json"
    manifest = home / "codex-lcd/installation.json"
    if not manifest.exists() and uninstall:
        print("No managed installation found.")
        return
    if target.exists() and not manifest.exists():
        raise SystemExit(f"Refusing to overwrite an unmanaged skill at {target}")

    previous = json.loads(manifest.read_text(encoding="utf-8")) if manifest.exists() else {}
    config = json.loads(registry.read_text(encoding="utf-8-sig")) if registry.exists() else {}
    command = None if uninstall else command_for(target)
    configure(config, previous.get("command"), command)

    if uninstall:
        save(registry, config)
        with hooks.state() as data:
            data.pop("turn", None)
        for name in FILES:
            (target / name).unlink(missing_ok=True)
        for folder in (target / "scripts", target / "agents", target):
            if folder.exists() and not any(folder.iterdir()):
                folder.rmdir()
        manifest.unlink()
        print("Removed Codex LCD hooks and skill. Retained the on/off preference.")
        return

    dependencies()
    for name in FILES:
        write(target / name, (SOURCE / name).read_bytes())
    save(manifest, {"command": command})
    save(registry, config)
    print(f"Installed {target}")
    print("Review the six Codex LCD hooks in Settings > Hooks or /hooks.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--uninstall", action="store_true")
    install(hooks.HOME, parser.parse_args().uninstall)
