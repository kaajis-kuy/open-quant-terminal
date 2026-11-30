# Batch 4H-4E — Volume Indicators Audit

## Audit baseline
- Base: Batch 4H-4D implementation head `d7871d602eab295eda1d3d763270ab0749f06960`.
- The canonical market bar contains OHLC and optional volume; no provider/database schema change is needed for a first volume-indicator family.
- `IndicatorCategory::Volume`, `IndicatorPaneKind::Volume`, and `IndicatorScaleKind::Volume` already exist in the shared contracts.
- The registry currently contains eleven definitions and no Volume-category definitions.
- `MarketTechnicalIndicators` dispatches Trend, Momentum and Volatility only; Volume currently falls through to the unsupported-category result.
- The chart currently paints raw volume bars in a fixed lower region. `setIndicatorPanes` rejects Volume panes, and there is no validated setter for volume-pane indicator series. This is the main UI integration gap.
- Existing VWMA is a Trend indicator and must not be counted as a Volume-category definition.

## Proposed bounded implementation
1. **On-Balance Volume (OBV)** — cumulative signed volume: add volume when close rises from previous close, subtract when it falls, unchanged when equal. Missing, non-finite or negative volume must produce unavailable output and break/reset the cumulative run; the next valid observation starts a new run rather than silently bridging missing data.
2. **Volume Simple Moving Average (Volume SMA)** — rolling arithmetic mean of valid non-negative volume over configurable period; gaps break contiguous windows.
3. **Money Flow Index (MFI)** — typical price `(high + low + close) / 3`, raw money flow = typical price × volume, positive/negative flow classified by typical-price direction; Wilder-style? No: MFI uses rolling positive/negative sums over the configured period and the standard 0–100 ratio. Invalid OHLCV breaks the contiguous window. Flat/no-negative and no-positive cases require explicit deterministic handling (100 when negative flow is zero and positive is nonzero; 0 when positive is zero and negative is nonzero; 50 when both are zero).

## Integration and contracts
- Add a Volume calculator behind the existing application dispatcher; do not move formula work into widgets.
- OBV and Volume SMA use the dedicated Volume pane and volume scale; MFI uses an independent 0–100 oscillator pane.
- Extend chart validation/rendering to accept aligned Volume-pane series while preserving existing raw-volume bars and atomic rejection of invalid pane updates.
- Keep one output point per input bar with exact timestamps. Warm-up and invalid data remain unavailable, never zero-filled.
- Enforce parameter bounds through the registry; no new dependencies, database migrations or provider changes.
- Add deterministic fixtures for price-direction changes, equal closes, missing/negative/non-finite volume, gaps, warm-up, MFI edge cases and timestamp alignment. Author/register tests only; do not run local/X230 tests before Batch 6. Automatic GitHub Actions may run.

## Explicit exclusions
- VWAP is deferred: current canonical bars do not carry exchange session identifiers or an explicit instrument timezone/session calendar. Anchoring VWAP to UTC calendar days would be misleading for instruments whose trading session differs from UTC.
- Accumulation/Distribution, Chaikin Oscillator/CMF, Ease of Movement, Klinger, volume profile, tick/delta volume, streaming calculations and provider/schema changes are deferred.
- No 50+ parity claim; this batch adds only three named definitions.

## Acceptance criteria
- Registry exposes OBV, Volume SMA and MFI in the Volume category.
- Dispatcher calculates all three with strict validation and stable formula versions.
- Volume chart pane supports aligned indicator series and retains base volume bars.
- MFI is rendered as a 0–100 oscillator.
- Missing data and numerical overflow never become zero or bridge invalid runs.
- Focused tests are authored and registered; documentation and all five Notion trackers are updated.
