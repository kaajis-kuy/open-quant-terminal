# Batch 4H-4C — Active Indicator Management Implementation

- Date: 2026-11-30
- Branch: `feature/batch-4h-4c-active-indicator-management`
- Audit: `planning/batch-4h-4c-indicator-management-audit`
- Status: implementation committed; tests authored, not intentionally run.

## Delivered

### Active instance editing
- Each active indicator row has an Edit action.
- Edit loads the selected instance's stored parameters into the registry-driven editor.
- Apply validates the edited config through `TechnicalIndicatorContracts::validateConfig` and updates only the matching stable `instanceId`.
- Cancel exits edit mode without changing the active config.
- The indicator selector is locked while editing so an instance cannot accidentally change indicator type.
- The instance's enabled state and identity are preserved; only its parameter snapshot changes.
- The row parameter summary refreshes after Apply.

### Pane presentation controls
- Oscillator/non-price indicator rows expose a pane visibility checkbox.
- Move-up/move-down actions reorder the active instance vector by stable instance ID, not captured row index.
- MainWindow calculates indicators in the panel's current configuration order and applies pane visibility by `instanceId`.
- Price-overlay indicators do not show a pane-visibility checkbox because their visibility semantics are distinct from oscillator panes.
- Removing an instance also removes its presentation visibility state.

### Chart validation and rendering
- `ResearchChartWidget::setIndicatorPanes` rejects blank or duplicate pane IDs before replacing current state.
- Invalid pane updates remain atomic: previously accepted pane state is retained.
- Hidden panes remain stored but are excluded from visible pane count, layout-height allocation and painting.
- Visible pane order follows the supplied pane vector; MainWindow supplies panes in active-instance order.
- Existing timestamp alignment and pane-kind validation remain enforced.

## Regression tests authored
- Panel: edit prepopulation, Apply, stable identity, same-indicator instance isolation, Cancel, pane visibility, pane ordering.
- Chart: hidden-pane filtering, visible pane order, duplicate/blank pane ID rejection and retention of prior valid state.
- Tests are source-authored only. No deliberate local/X230 testing was performed before Batch 6.

## Scope boundaries
- No new indicator formulas or 50+ catalog parity claim.
- No persistence of pane layout, resizing, crosshair, advanced axis editing or new series styles.
- No provider/streaming changes, schema migrations, third-party dependencies, trading signals or wallet/order mutation.
- GitHub Actions triggered automatically by pushes are reported separately from the deliberate post-Batch-6 testing phase.
- Implementation PR remains Draft/Open/Unmerged; no merge without explicit maintainer permission.

## Commits
- Implementation commits are recorded on the branch history. The branch tip must be checked before associating any CI result; only exact-head CI can establish Build/CTest status.
