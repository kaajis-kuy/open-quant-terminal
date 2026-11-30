# Batch 4H-4C — Active Indicator Management and Pane Controls Audit

- Date: 2026-11-30
- Audit branch: planning/batch-4h-4c-indicator-management-audit
- Base: feature/batch-4h-moving-average-overlays
- Verified base CI: GitHub Actions run #937, commit ec29bb6a4c15680a3aeaf729528c935addec8cad, Configure/Build/CTest success (45/45).

## Scope objective

Complete the management loop for the existing seven-indicator catalog without expanding the formula catalog in this slice:
1. Edit parameters on an already-added indicator instance.
2. Control visibility and ordering of indicator panes.
3. Preserve stable instance identity and deterministic recalculation after edits or pane-control changes.
4. Add regression tests for edit/apply/cancel, per-instance isolation, pane visibility/order, invalid updates and state retention.

This slice does not claim the 50+ indicator target; catalog expansion remains a separate staged task.

## Source audit findings

### 1. Indicator instance management

- src/app/TechnicalIndicatorPanel.h builds editors from registry metadata and supports adding, enabling/disabling and removing instances.
- InstanceRow stores the config and row widget, but the row has no edit action. The parameter editor at the top only configures the next instance to be added.
- The panel callback publishes the full configuration vector. This is a suitable existing boundary for an atomic edited configuration to flow into the application calculation path.
- The prior CI correction synchronously destroys parameter editor widgets on selector changes; new edit UI must retain that cleanup discipline and avoid stale object-name matches.
- Current test tests/tst_technical_indicator_panel.cpp covers selector defaults, add, enable and remove, but not editing an existing instance or isolating changes between multiple instances.

### 2. Chart pane model and rendering

- ChartPane already contains stable id, visible and ordered series fields in src/application/TechnicalIndicatorContracts.h.
- ResearchChartWidget::setIndicatorPanes() validates each series against the market timestamp axis and atomically replaces the pane vector, but does not reject duplicate/blank pane IDs or expose pane visibility/order controls.
- ResearchChartWidget::paintMarket() currently paints every pane in vector order and computes pane height from the full vector; it does not honor ChartPane::visible.
- MainWindow constructs oscillator panes in the calculation-result order. No UI currently exposes pane hide/show or reorder actions.
- Existing chart tests cover alignment, invalid update rejection and clearing. They do not cover hidden panes, reordering or duplicate pane identity.

### 3. Architectural fit

- Keep calculation and chart display configuration separate: indicator configs remain application calculation inputs; pane order/visibility is presentation state.
- Keep the UI dependent on application-level indicator configs and chart pane descriptors, not providers or SQLite.
- Preserve exact timestamp alignment, atomic chart-state replacement, Economic chart isolation and current default pane order.
- Do not persist pane layout in this slice unless a repository settings contract already exists and the audit confirms a small, backwards-compatible implementation. Default behavior must remain all panes visible in calculation order.

## Proposed implementation and acceptance criteria

### 4H-4C-A — Edit active indicator parameters
- Add an Edit action per active instance.
- Load the selected instance's effective parameters into a dedicated editor state.
- Apply validates against its registry definition and updates only the matching stable instance ID.
- Cancel leaves the active configuration and calculation unchanged.
- Recompute/publish only after successful Apply; retain enabled state and instance identity.
- Two instances of the same indicator must remain independently editable.

### 4H-4C-B — Pane visibility and ordering
- Add per-pane visibility control and move-up/move-down controls in the active-indicator management UI (or a clearly separated pane-control section).
- Match pane controls by stable instance/pane ID, never by row index captured in a callback.
- ResearchChartWidget must omit hidden panes from both layout height calculation and painting, while retaining their data/configuration for immediate restoration.
- Reordering must be deterministic and must not alter calculation output series or timestamps.
- Reject invalid pane sets atomically: duplicate/blank IDs, unsupported pane kinds, malformed series or timestamp mismatch.
- Preserve all-visible, registry/calculation order defaults for existing users.

### Tests
- Panel: edit prepopulation, apply, cancel, per-instance isolation, validation failure and notification counts.
- Chart: hidden pane omitted from layout/paint model, re-show restores it, ordering is honored, duplicate IDs rejected atomically, previous panes retained on invalid update.
- MainWindow: UI changes route through the existing callback and refresh the Market chart without touching Economic chart behavior.

## Explicit exclusions
- No new indicator formulas or claim of 50+ parity.
- No area/step/point rendering styles, pane resize drag handles, crosshair synchronization or advanced axis editor.
- No multi-symbol overlays, streaming/live market data, provider changes, schema migration or third-party dependencies.
- No trading signals, order placement, broker/wallet actions or live execution.
- No local/X230 testing before Batch 6.

## Verification and delivery gate
- Tests may be authored with the implementation, but deliberate local tests and X230 testing remain deferred until after Batch 6 per maintainer policy.
- Automatic GitHub Actions triggered by pushes may run; report them separately and claim success only for the exact current commit after Configure, Build and CTest complete.
- Implementation PR remains Draft/Open/Unmerged until maintainer review; do not merge without explicit permission.
