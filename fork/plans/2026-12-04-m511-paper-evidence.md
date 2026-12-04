# M511 scale integration paper evidence

## Test print: confirmed by the operator, 2026-12-04
- Initiated manually on the scale: Settings > Connection > Bluetooth printer > Test print. No duplicate test request sent by this agent.
- Firmware: v0.8.3, integration commit 51b4c2c, normal upload completed and normal boot confirmed with saved setup retained.
- Paper: 38 mm wide, approximately 30 mm long (operator report).
- Content: SpoolmanScale heading, black TEST PRINT band, M511 38x30 v0.8.3, donation text on the left, QR on the right.
- Text reported crisp; QR modules sharp and square, with quiet zone visible.
- One horizontal crease crosses the model/size/build line. The operator attributes it to tape crimping while the printer is on standby, a hardware observation rather than a driver defect. This causal attribution is operator-reported, not independently diagnosed here.
- Photo reviewed by the coordinating hub, not available on this box or directly inspected by this agent.
- QR scanning/destination not reported. Visual appearance is not scan verification.

## Real spool label and QR: confirmed by the operator
- Standard arrangement; 38 mm wide, approximately 30 mm long.
- Content: Sunlu; black PLA band; High Speed Black; Spoolman: #6; Colour: #000000; First used: 19.08.26; SpoolmanScale on the left and QR on the right.
- Clean print, no crease. Photo seen by the coordinating hub, not directly inspected by this agent.
- The maintainer reports: "QR code works and looks good" and confirms it scans to the spool. Spool QR acceptance passed; exact URL not supplied.
- Initiating path confirmed by the maintainer in Q12: the scale's own print flow. Scale spool-label acceptance passed; this does not cover web printing.

## Web Labels print: confirmed by the operator
- After power-cycling the M511, the operator used web Labels Print label for Sunlu High Speed White, spool #4.
- Clean paper, 38 mm wide and approximately 30 mm long: Sunlu, PLA band, High Speed White, Spoolman #4, Colour #FFFFFF, First used 28.08.26, SpoolmanScale, QR. Photo seen by hub, not directly by this agent.
- Firmware session log confirms request at device17:12:52, Brady job Successful at17:13:12, closed session and spool#4 result0. Subsequent API state reports label sent successfully.
- Web print path paper acceptance passed. Screenshot retained the earlier connection error; browser status-refresh investigation is separate.
- Previous web attempt after roughly four idle minutes advertised but connection timed out at8s. Power-cycle recovery supports an idle/peripheral-state hypothesis, but does not establish sleep as the cause.

## Idle media-check evidence and approved recovery
- Device17:23:32-39: fresh connection and PICL media reads after approximately10 minutes without a logged printer session. Cartridge5153508 and geometry read successfully; session closed normally. A second check17:23:47-56 also succeeded. Displayed M5C-1500-5 was fresh, not cached failure state.
- These observations contradict deterministic idle lockout. The original intermittent8-second connection timeout cause remains unproven; no claim that sleep is established.
- Q19A approves exactly one M511-only rc13 pre-connection retry after1 second (existing8-second timeout and rc574 handling retained), no protocol/job replay, translated wake guidance, both model captions and web status polling/pending fixes.

## Final Q19 verification: passed
- Firmware b16c859, both builds and20 host scripts passed, normal upload completed. Operator reports printer idle since upload; device boot17:41:38, final web request17:53:24 (approximately12 minutes later).
- Operator selected Sunlu High Speed Grey, spool #3, and pressed web Print label once. Paper printed and web showed The label was sent to the printer.
- Log correlation: request spool#3 at17:53:24; discovered same printer17:53:26 at-57dBm; connected17:53:30; submitted NEW job aedfe33bde13faf19565c1bb00000001 at17:53:31; matching PICL0029 Successful and terminal job Successful at17:53:44; session closed, spool#3 result0 and PrintCard result0.
- The initial status query contained an older job's success; it was not used as this job's completion. Final completion matched the newly submitted job ID above.
- Live API subsequently showed spool#3 Sunlu High Speed Grey and successful lastPrint with empty lastReason. This corroborates the operator's fresh browser success, not a stale/intermediate verdict.
- No connection timeout or extra-attempt log occurred; this idle print connected on its first attempt. New retry safety/bounds are host-tested; physical timeout-recovery effectiveness was not exercised by this successful run.
- Test-label donation QR scanning remains unreported; real spool QR acceptance is passed. No additional print requested.

No additional print is authorized by this evidence report.
