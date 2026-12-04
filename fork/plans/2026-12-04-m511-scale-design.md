# M511 scale integration design

Status: approved by the maintainer, Q3 A (2026-12-04).

## Intent and scope
Print spool labels on the M511 from the real scale and its existing web controls. Offer only M511, not M211. Preserve all existing NIIMBOT and Phomemo behavior, settings, layouts and templates. No copies or cut controls, NVS wipe, partition changes, or vendor source inspection.

## Approaches and decision
Content-following length would reduce blank tape but needs content measurement across every arrangement and orientation. The maintainer selected fixed nominal 38 x 30 mm on continuous tape instead. Reuse the existing fixed-stock layout machinery at that size; no new layout engine or automatic trimming. This explicitly replaces the original content-following requirement.

## Model and stock
Append M511 and Brady protocol enum values without changing existing persisted values or keys. Extend shared profile/model tables so the scale printer screen, web /printer cards and /label model dropdown offer BRADY M511: 38 mm, 300 dpi, thermal transfer, experimental.

Offer one Brady stock: "38 mm continuous", with explanatory text "38 x 30 mm nominal". Keep other printers' stock offerings unchanged. Selecting, saving and reloading the M511 keeps the selected device and stock. Reuse Scan for devices and the existing device selection flow.

## Geometry and preview
Use the shared fixed-stock renderer with existing arrangements, fields and landscape/portrait choices. The physical print canvas is 450 dots across the head. Store nominal 38 x 30 mm, not the computed dot dimensions. Move our bradyContinuousRows helper from fork/brady-test/labels.h into src and reuse it in both builds. Its measured rule is round(length_in * 300 * 0.96): 1500 mils -> 432 rows, 500 -> 144, 250 -> 72. A nominal 30 mm feed produces 340 rows. Row storage uses 57 bytes, with the unused six bits clear; wire width stays 450, not 456.

Determine the canvas before drawing, rather than scaling a completed bitmap. Render text and QR directly into it, retaining square QR modules and quiet zones. Reuse the same dimensions for scale previews, web previews, test prints and normal prints. Orientation changes content placement inside the physical canvas, not which dimension spans the head. Existing layouts' content limits remain; no new dynamic length or layout redesign.

Preview describes nominal stock and print content, not guaranteed cut length. The maintainer reports 432 rows produced 40 mm paper and 72 rows produced 8.6 mm paper, both 38 mm wide. Record these as human-reported M511 measurements, separate from older M211 evidence.

## Transport and state
Route the shared labelPrinterPrint entry point to the existing Brady driver for M511 only. This covers the printer test, scale print flow and /label Print label action; browsers request scale printing, never print directly.

Open the M511 session, obtain fresh media/status and validate supported geometry and readiness before sending. Resolve PartName through the driver's existing live-media mapping; refuse missing or unsupported PartName, incompatible stock or changed media. Never enable the bench omit_part option. Keep M211 driver behavior and tests intact. Report device/transport failures and unconfirmed outcomes without automatic retry.

Show M511 printer and media state on the printer screen using the existing application/BLE scheduling pattern, not concurrent web-handler BLE access. Distinguish unknown/disconnected state from last-observed ready state; invalidate stale media on disconnect or device change. Use existing translated strings where possible and add German/English plus generated French for new user-visible text.

## Verification and delivery
Add host checks for appended enum values, M511 profile/media compatibility, 450-dot width with padded storage, measured height conversion, preview/print geometry, and missing PartName refusal. Exercise all existing arrangements and both orientations. Run every Python test, scripts/check.sh, conventions and both firmware builds with separate PlatformIO core directories as required by AGENTS.md.

Review the connected print paths and regressions before flashing. Normal scale upload is allowed; preserve NVS and partitions. Before every print, ask permission with expected output; afterward request paper confirmation. Verify the test print, scale spool print, web label print and QR destination. Attach available logs/photos to Progress; never invent paper evidence. Open a PR from brady-scale-ui into brady-m211 only after required checks pass; the maintainer merges.

## Builder-owned details
Keep implementation within existing service/render/UI boundaries. Choose exact helper placement, state refresh cadence and test seams after tracing their callers. No extra options, dependencies or infrastructure. If fixed-stock adaptation cannot preserve readable QR and existing arrangements within this canvas, stop and ask rather than silently changing the design.
