# Batch 4H-4B — Indicator parameter editor CI correction

## Evidence
GitHub Actions run #935 built successfully, then CTest reported 44/45 passing. The only failure was `tst_technical_indicator_panel::buildsRegistryDrivenParametersAndInstances`: after switching the selector from SMA to RSI, `findChild("indicatorParameter_period")` returned the old SMA editor (value 20) instead of the RSI editor (default 14). Qt's deferred `deleteLater()` left the old widget discoverable until the event loop processed deferred deletion. The same rebuild path emitted `QFormLayout::takeAt: Invalid index 0` because the loop called `takeAt(0)` once after the form became empty.

## Correction
`TechnicalIndicatorPanel::clearParameterEditors()` now loops while the form layout count is positive, takes only valid items, synchronously deletes each removed widget and layout item, then clears the editor registry. This prevents stale object-name matches and avoids the invalid-index warning.

## Verification gate
The fix is committed on `feature/batch-4h-moving-average-overlays`. The automatic GitHub Actions run triggered by the commit must complete successfully before this correction is considered verified. No local/X230 tests were run; this does not change the agreed testing policy.
