---
name: codex-lcd
description: Control, install, or troubleshoot the PICnUSB LCD activity monitor for Codex. Use for LCD status on/off, status checks, clearing the display, or an LCD demo.
---

# Codex LCD

Run `python -E -B "<skill-directory>/scripts/worker.py" ACTION` with the
absolute path to this skill. Map the user's intent to one action.

| Request | Action |
| --- | --- |
| LCD status on | `on` |
| LCD status off and clear | `off` |
| LCD status or connection check | `status` |
| LCD clear, keeping the preference | `clear` |
| LCD demo | `demo` |

The prompt hook handles standalone `enter the matrix` automatically when
monitoring is off. Let it type `Wake up, Neo...` and enable monitoring without
running a manual command. The greeting stays until the next prompt.

Report the actual result. A busy or absent display does not prevent saving
the on/off setting. Only run a demo when requested. Hooks manage ordinary
turns automatically. Do not send manual progress updates or prompt content.

For installation or updates run `python -B "<skill-directory>/scripts/install.py"`.
Use `--uninstall` only for removal. Check hook trust in Codex Settings or
`/hooks` if installed but inactive. Never change trust on the user's behalf.
