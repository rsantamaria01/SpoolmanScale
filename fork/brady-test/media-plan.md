# M511 live-media extension

Approved Q9 A; execute inline as the maintainer requested. Extends the original design/plan.

## Design
Use existing PICL parser and model-specific conversion, not another media manager. Track 004D identity and 0066 lock state in addition to existing properties. On media/door transitions invalidate readiness, advance a generation, and query a complete fresh media set. Do not print from mixed old/new properties. Keep M211 behavior and tests unchanged. M511 X/Y placement follows confirmed capture (zero), not inferred PICL offsets.

A fork-only host JSON history stores stable complete media snapshots from harness logs, deduplicated by identity and geometry, without vendor tables. No new ESP32 NVS format. Choose QR/text from live width and fixed length; continuous length remains caller-chosen. Only current continuous cartridge is physically available.

## Steps
- [ ] Add failing host cases for M511 unit conversion, multiple widths, die-cut, and door/identity refresh; preserve M211 golden tests.
- [ ] Implement complete snapshot refresh and generation-based stale-job rejection in brady.h/cpp; subscribe 004D and 0066 for M511 only.
- [ ] Test adaptive QR/text selection, tiny media and fixed-length constraints; implement in fork labels.
- [ ] Test deduplicated JSON history, malformed log/store safety; implement host-only store and stable harness media logs.
- [ ] Make one controlled print omitting only M511 PartName. Ask the maintainer after the print. If rejected, try generic only as a separate diagnosed experiment, retaining exact captured-name fallback and documenting limits.
- [ ] Verify refresh during a new door/reseat window with the maintainer after listener is connected.
- [ ] Independent review of extension; fix important findings; run all AGENTS checks and both builds.
- [ ] Save observed facts and experimental limits in fork evidence and Hindsight; commit explicit files, push job branch and open PR into origin/brady-m211. State M211 hardware is unavailable, historical paper verification 2026-11-20, current host tests only.

No additional design gate: the maintainer explicitly approved and instructed execution. No M211 hardware access, no scale USB access, no private SDK capture in Git.
