# AGENTS.md (fork-only: rsantamaria01/SpoolmanScale)

the maintainer's fork of Niko11111/SpoolmanScale (GPL-3.0), ESP32-S3 filament scale firmware (PlatformIO, Arduino core 3.3.12 on ESP-IDF 5.5, NimBLE, LVGL). The fork exists to add Brady BLE label printers (M211 first, M511 later) in a way that can go upstream as a pull request.

This file, the `esp32-brady-test` env and anything under `fork/` are fork-only. They never go into an upstream PR.

## Current mode
- Integration branch: `brady-m211` on `origin` (rsantamaria01/SpoolmanScale). Job branches come off it.
- Push gate: push your job branch to `origin` and open a PR into `brady-m211`. the maintainer merges. Never push to `brady-m211` or `main` directly.
- The only remote is `origin` (the fork). Niko11111/SpoolmanScale is deliberately not configured as a remote: never add it, push to it, or open PRs or issues there. After hardware testing, the maintainer opens the upstream PR himself from the fork.
- Upstream's `.gitignore` ignores everything except a whitelist (`src/`, `test/`, `scripts/`, `tools/`, `platformio.ini` ...). Commit fork-only paths such as `fork/` with `git add -f`; never edit `.gitignore` for them. Check `git status --ignored` before every commit so no new file is silently left out.
- CI: upstream workflows may run on the fork; they must stay green for `wt32-sc01-plus`.

## Upstream-friendly rules
- Read the existing printer drivers before writing one: `src/services/label_printer.{h,cpp}`, `niimbot.{h,cpp}`, `phomemo_m_series.{h,cpp}`, `ble_service.{h,cpp}`, `label_raster.h`. Match their structure, naming and comment style (a header block that says what the file is and where the protocol facts come from; comments explain why).
- Brady code lives in `src/services/brady.{h,cpp}` and reuses `ble_service` for transport.
- `LabelPrinterModel` and `LabelPrinterProtocol` values are NVS content: append new values at the end, never renumber or reuse.
- Protocol sources: JonBons/hacs-brady `specs/brady_m211_bluetooth_protocol.md` (MIT) and gitlab ggiesen/pybrady. Use them as facts and credit them in the header comment, like `niimbot.h` credits niimbluelib. Never copy Brady binaries, fonts, `.BWS` templates or decompiled code.
- Keep the house rules: no em-dash (U+2014) anywhere; files under 1000 lines; functions with at most 5 parameters (otherwise a struct); every UI string through the string table with German and English (French via `tools/lang_fr.py`).
- Never put the maintainer's personal name in committed content, commit messages or PR text; use "the maintainer", "the operator", "the user", or passive voice. Keep Git author identity unchanged.
- Treat the hacs-brady spec as unverified: its README says raster polarity and VGL framing were never captured from a live M211. What the real printer does wins. Record every confirmed or corrected fact.

## Checks (all must pass before a PR)
- The scale build must use the committed `dependencies.lock`; if it re-solves dependencies, stop rather than committing a new lock.
- `scripts/check.sh`
- `python3 scripts/check_conventions.py` (the baseline may stay or fall, never rise)
- `python3 test/<file>.py` for every file in `test/`, plus new host tests for pure logic (packet framing, GUID byte order, VGL encoding)
- `pio run -e wt32-sc01-plus` still builds (the real scale target, ESP32-S3), using the default PlatformIO folder /root/.platformio.
- Build and flash the plain-ESP32 env ONLY from its own PlatformIO folder: `PLATFORMIO_CORE_DIR=/root/.platformio-brady pio run -e esp32-brady-test`. Reason: the scale env's `custom_sdkconfig` rebuilds the shared Arduino libs and forces a platform reinstall; pioarduino's inner Core (penv, 6.2.0.post1) then fails the platform's ">=6.2.0" check, removes the platform and the build dies with a missing `.sconsign313.tmp`. If that error still appears, rerun once (a fresh platform install passes). Never edit either PlatformIO install by hand.
- `pio run -e esp32-brady-test` builds when you touch the Brady code

## Hardware on this box (rs-lxc-33, CT 159)
Three devices sit next to Proxmox node rs-srv-01. The two boards are bind-mounted into this container only at container start: after any replug, someone with host access must run `pct reboot 159`. You cannot: ask the maintainer.

- `/dev/ttyUSB0`: plain ESP32 dev board (ESP32-D0WD-V3, CH340 bridge 1a86:7523), runs the fork-only `esp32-brady-test` harness. Flash: `PLATFORMIO_CORE_DIR=/root/.platformio-brady pio run -e esp32-brady-test -t upload --upload-port /dev/ttyUSB0`.
- `/dev/ttyACM0`: the maintainer's assembled SpoolmanScale (WT32-SC01 Plus, ESP32-S3 native USB 303a:1001), running the real firmware with his calibration and settings in NVS. Flash: `pio run -e wt32-sc01-plus -t upload --upload-port /dev/ttyACM0`. Never run `erase_flash`, change partitions or wipe NVS on it without asking the maintainer first. It does not print on its own: the maintainer uses it.
- Read serial ports non-interactively with a timeout (pyserial is in PlatformIO's venv); never leave an interactive monitor blocking a turn. A port that is an empty regular file (not a character device) means the board is unplugged or the CT was not rebooted.
- Brady M211: no longer on the bench (the maintainer no longer has it, 2026-12-03). Never try to connect to or print on one. Keep its code path and host tests green: they encode facts verified on paper on 2026-11-20 (cartridge M21-750-595-WT).
- Brady M511 (300 dpi, up to 1.5 in M4/M5 cartridges): cartridge B-595 vinyl 1.5 in x 25 ft continuous, black on white. Per the hacs-brady spec it speaks the same VGL6 stream as the M211 and needs no session-ownership write; unverified until it prints.
- Only the maintainer can see the paper. After every print, ask him what came out (`question ask`) and say what he should expect to see. Keep test labels short to save tape.

## Memory
Hindsight bank `personal` (MCP `hindsight`), tag `project:spoolmanscale`, document ids `spoolmanscale/<type>/<slug>`. Background: `spoolmanscale/decisions/2026-11-19-brady-driver`, `homelab/services/rs-lxc-33`. Save confirmed protocol facts and gotchas to `spoolmanscale/learnings`. Never store secrets.
