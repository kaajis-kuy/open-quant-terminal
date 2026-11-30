# Batch 4H-4E — Volume Indicators

**Status:** implementation prepared; verification pending GitHub Actions.  
**Scope:** OBV, Volume SMA, Money Flow Index (MFI).  
**Base audit:** `planning/batch-4h-4e-volume-indicators-audit`.

## Implemented

- Added `MarketVolumeIndicators` application calculator and dispatcher routing for the Volume category.
- Registered three definitions:
  - `obv`: On-Balance Volume, cumulative signed volume based on close direction.
  - `volume_sma`: rolling arithmetic mean of non-negative volume, configurable period 1–5000.
  - `mfi`: Money Flow Index, rolling positive/negative typical-price money-flow ratio, configurable period 1–5000, fixed 0–100 scale.
- OBV and Volume SMA use the dedicated Volume pane; MFI uses the independent oscillator pane.
- Added atomic, timestamp-aligned volume-series validation and chart rendering while retaining the original raw-volume histogram.
- Routed Volume-pane outputs from the existing market indicator workflow.
- Updated registry-count and selector expectations to fourteen definitions.

## Data and numerical rules

- Volume must be present, finite and non-negative. Invalid volume creates an unavailable point and resets OBV continuity / rolling windows.
- OBV starts each valid contiguous run at zero. Equal closes leave the cumulative value unchanged.
- Volume SMA requires a full contiguous period; warm-up is unavailable, not zero.
- MFI requires valid finite OHLC and non-negative finite volume. Invalid bars split the calculation into independent contiguous runs.
- MFI edge cases: 100 when positive flow exists and negative flow is zero; 0 when negative flow exists and positive flow is zero; 50 when both are zero.
- Output vectors preserve one point per input bar and exact timestamps. Non-finite calculated outputs remain unavailable.
- No database migration, provider change, or new third-party dependency.

## Deferred

VWAP remains deferred until canonical market data models instrument session/timezone boundaries. UTC calendar-day anchoring would be unsafe for markets with different session conventions. Accumulation/Distribution, Chaikin family, Ease of Movement, Klinger, volume profile and streaming/tick-volume features are outside this slice.

## Verification policy

- Deterministic tests authored and registered for OBV direction/equal closes/gaps, Volume SMA warm-up and gaps, MFI edge cases and invalid OHLCV, timestamp alignment, dispatcher integration, and chart atomic validation.
- Per project policy, no local/X230 tests were executed before Batch 6. Automatic GitHub Actions may execute CI.
- Do not claim verification until CI for the exact latest commit completes successfully.
