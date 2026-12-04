# M211 / M511 bench harness (fork only)

This classic ESP32 environment compiles the actual `ble_service.cpp` and `brady.cpp`.
It has no display, scale, backend, SD card or saved model profile.
M511 support is experimental until the hardware evidence below is collected.
The approved M511 job authorizes uploading only to /dev/ttyUSB0; never access the scale port.

## Hardware gate

Do not open `/dev/ttyUSB0` or `/dev/ttyACM0` while they are placeholder files.
Ask the maintainer first: **A: board and printer are ready, CT rebooted** or
**B: later, open the PR as draft**. Replugging requires the host operator to reboot
CT 159. Do not change the infrastructure from this harness.
After A, verify the selected path is a character device and identify the chip with
PlatformIO's esptool (`chip_id`) before uploading. The board must be classic ESP32.

```sh
PLATFORMIO_CORE_DIR=/root/.platformio-brady pio run -e esp32-brady-test
PLATFORMIO_CORE_DIR=/root/.platformio-brady pio run -e esp32-brady-test -t upload --upload-port /dev/ttyUSB0
# Pyserial for bounded serial sessions:
/root/.platformio-brady/penv/bin/python
```

Use bounded pyserial sessions at 115200 baud, never a blocking monitor. Save logs
outside tracked source, then attach them to the Paseo Progress dashboard. Opening
the port can reset the board depending on DTR/RTS; disable those when possible.
There is no automatic connection or print. First boot enables the existing shared
transport's `spoolscale/ble_on` key and restarts once to retain controller RAM.
The harness stores its random ownership UUID in `brady-test/owner` before using it;
a failed save or invalid stored identity blocks connection. Do not erase NVS to
work around an ownership error without asking the maintainer.

## Commands, one per line

- `scan`: FD1C-advertising devices only; disconnect first.
- `connect aa:bb:cc:dd:ee:ff`: scan for the name, select M211/M511, subscribe and request status. Only M211 writes ownership; missing or ambiguous names are refused.
- `status`: pump replies; print geometry, validity/error bits and job result.
- `print test`: border, 1 mm grid, small BRADY OK inscription.
- `print spool`: MAKER, PLA, BLUE, 123. M211 remains text-only; M511 adds a QR carrying `WEB+SPOOLMAN:S-123`, the scale's no-server Spoolman format (text, not a webpage).
- `cut`: explicit cut command; result is unconfirmed, not proof of a physical cut.
- `disconnect`: close GATT, preserving persisted ownership.

Printing requires all four geometry properties, die-cut flag (0013), cartridge
ID (002A) and all seven requested safety properties to be valid and clear.
The verified M21-750 reports raw PICL width/x/height/y = 75/0/0/0 and cartridge
ID 72, producing an unchanged 152-dot page. The assumed 1/100-inch PICL units
and nonzero offsets are experimental for other cartridges, bounded to the head;
unknown stock never claims the M21-750 part name. Continuous media uses the caller's
length; die-cut media requires the reported fixed length. Both sample labels use
56 rows (about 7 mm at 203 dpi) on the current continuous cartridge,
at the maintainer's request to minimize waste. The captured app page was 152x114; the shorter
page was accepted in both ESP32 paper tests. Actual tape length and minimum
physical feed/cut length remain unmeasured. This fits all four sample text rows
including the large ID. M511 uses 300 dpi, a provisional maximum of 450 dots,
83 diagnostic rows and 236 spool rows (about 7 and 20 mm). Unknown M511 part names
are omitted rather than guessed from numeric IDs. The existing LVGL Nayuki QR
encoder is compiled alone, with standard assertions, not the UI runtime.
Harness buffer limit is 32768 bytes; too-small labels are refused,
not silently clipped. Test glyphs are original 3x5 diagnostic drawings under this
repository's GPL-3.0 license, not a Brady font.

After **each** print ask the maintainer what came out and request a photo. First expect a
complete rectangle, evenly spaced grid and readable BRADY OK on white stock.
Second expect four text rows; M511 also has a QR on the right with four white quiet
modules on each side. Ask the maintainer to scan it and report the exact payload. Check orientation,
clipping, spacing and polarity. A correlated `Successful` reply alone does not
prove correct paper. Never automatically replay an unconfirmed job.

## Sources and unverified assumptions

Protocol facts: JonBons/hacs-brady (MIT), commit
`19ed2251a1e95bcb102a1fc40ad48c960291d0cd`,
`specs/brady_m211_bluetooth_protocol.md` and Python protocol/client/vgl/render;
that spec cross-checks ggiesen/pybrady. No proprietary fonts, binaries or templates
were copied. NimBLE API checked against upstream tag 2.5.1 because Context7 quota
was unavailable: `subscribe(false, callback)` selects indications;
`writeValue(..., true)` requests acknowledgement.

Q14: the maintainer confirmed the official-app TEST printed correctly. Its private BLE capture
shows JobName first (no 12-byte outer wrapper), PartName M21-750, p/o/O/b +00,
M=01, PageSize, W=00, A/Q/a, IBUlbl0, X/Y=0, RLE rows, final Y at page height,
image end, a/G/A, then JobNameEnd last. The encoder now generates this sequence
from our own raster, without repeat-row optimization, printable-size/offset commands
or speculative margins. No captured IDs, ownership bytes or raw capture enter Git.
Fresh 32-hex correlation names avoid assuming how shorter names are handled;
0029 accepts an exact name followed by colon and zero or one space.

On 2026-11-20, both generated 152x56 RLE labels received fresh correlated
`Successful` replies and the maintainer confirmed their paper output (Q18/Q19 A). The
border/grid printed correctly; the spool label showed MAKER, PLA, BLUE and large
123, small but visible, across the 0.75-inch tape with rows along the roll.
See [sanitized hardware evidence](hardware-evidence.md).

Still to verify: measured grid dimensions, full-width edge precision and physical
feed/cut length. The 152-dot page does not prove all 152 dots are printable.
Nonzero offsets and general PICL units are experimental and require a real cartridge
to calibrate; only the raw 75 -> 152 mapping and chip ID 72 with M21-750 part name
have paper confirmation. Ownership flag variants
and long-transfer flush behavior also need further testing. The Python source contains BlueZ-specific workarounds;
they are not assumed to apply to ESP32. No mixed-write retries or print replay.
Follow the active job's upload authorization and ask the maintainer after every print;
software checks are not hardware proof. Stop after two diagnosed M511 rejections
and ask for an official-app capture instead of guessing further.
If claim fails, stop and ask the maintainer to close the Brady app or hold printer power for
5 seconds until the Bluetooth LED pulses. Record only hardware-confirmed facts
in Hindsight `personal`, under `spoolmanscale/learnings`.

## Software checks

Build the scale env with default `pio run -e wt32-sc01-plus`; always build and
flash the plain-ESP32 env with `PLATFORMIO_CORE_DIR=/root/.platformio-brady`.
They must not share `/root/.platformio`: alternating environments rebuilds the
scale's custom Arduino core and can trigger a platform reinstall failure. Use the
scale env's installed ArduinoJson for host tests. Run every `test/*.py` directly,
`scripts/check.sh`, `python3 scripts/check_conventions.py`, and both firmware builds. This directory
and environment are fork-only and must not accompany an upstream patch.
