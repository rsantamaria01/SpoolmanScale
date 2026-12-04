# M511 hardware evidence, 2026-12-03/04

Only protocol facts and observations are recorded here. Private black-box BLE captures remain outside Git under /root/scratch; generated serial logs are Progress deliverables under /tmp/opencode.

## Confirmed
- Plain ESP32-D0WD-V3, M511 firmware 2.0.1005769, B-595 1.5-inch continuous cartridge. No ownership characteristic write; MTU 156 and indication replies work.
- PICL 000C/D/E/F = 1500/206/0/0, 0013=False, 004D=5153508. 002A explicitly returns Property Not Found. Width converts in thousandths of an inch at 300 dpi to 450 dots. M211 retains its separate hundredths-of-inch mapping.
- Successful SDK stream: JobName first, PartName M5C-1500-5, document/copy counts +0001, collate 0, p/o/O/b +00, cut 0, page size, A/Q/a, IBUlbl0, X/Y=0, raster, image terminator, a/G/A, JobNameEnd. No W command or final Y is needed. Raw 000D=206 is not used as a raster offset by the captured SDK.
- Generated diagnostic 450x83 and spool QR 450x236 both returned exact new-job-correlated 0029 Successful. Q6: grid perfect, across-tape orientation correct, diagnostic text small. Q7: text looks good (preference 10-20% larger), QR scans; photo supplied. QR payload generated is WEB+SPOOLMAN:S-123; exact decoded text was not separately reported.
- Final firmware: unlock/re-lock without cartridge removal produced 0066/0006=True then False, a complete automatic media reread and stable unchanged MEDIA JSON. Door open/close alone produced no notification in this test. These are observations on this firmware, not a universal door-sensor mapping.
- Exactly one authorized post-refresh 450x86 diagnostic with PartName included returned correlated Successful. Q16 A confirms complete border, 1 mm grid, BRADY OK and normal LEDs. Final log: /tmp/opencode/m511-final-door-print.log.

## PartName omission: unsafe, experiment closed
Omitting only the PartName command gave no matching terminal result. The authorized repeat ended Unconfirmed and the operator observed warning light plus first battery LED blinking. Treat PartName as required on this setup. No generic-name attempt was made. The operator power-cycled before an error snapshot could be taken, so the fault-state PICL is unknown. Post-power-cycle snapshot reports normal fault flags, unchanged media, empty 0029, and 0016=91 versus 93 in the earlier SDK snapshot. Log: /tmp/opencode/m511-after-powercycle.log.

Use the first ten characters of the known supply name (M5C-1500-5). The opaque 004D Y-number does not establish a derivation for other supply names. Current driver part selection remains specific to the tested stock; automatic geometry/history does not mean arbitrary-cartridge printing is proven.

## Length and remaining limits
SDK nominal 1.5/0.25/0.5-inch jobs encode 432/72/144 rows: round(nominal inches * 300 * 0.96). This factor applies only to caller-chosen continuous harness page length, not PICL die-cut dimensions. Operator measurements: H432 label about 38x40 mm; H72 about 38x8.6 mm. Added physical feed/cut length is not a fixed calibrated constant. Actual margins were not measured.

Only this continuous cartridge was available. Other widths, die-cut length, actual cartridge identity changes and raw-row fallback have host coverage or reference facts but no hardware verification. Multiple copies/cut-each were observed in SDK captures, not implemented as harness features. No vendor table, template, binary, font or SDK code was copied.

M211 hardware is no longer available and must not be accessed. Existing M211 golden-stream, geometry and transport tests remain green; historical paper evidence is from 2026-11-20. Scale USB was never accessed.
