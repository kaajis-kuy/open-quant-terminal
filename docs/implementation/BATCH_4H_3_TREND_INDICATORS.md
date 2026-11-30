# Batch 4H-3 — Initial Trend Indicator Registry and Calculations

**Status:** initial calculation slice authored; runtime verification deferred.  
**Branch:** `feature/batch-4h-moving-average-overlays`  
**Date:** 2026-11-30

## Scope

Add the first reusable technical-indicator registry and implement the initial trend/moving-average family using the generic contracts from Batch 4H-2.

## Implemented in source

### Registry

`src/application/TechnicalIndicatorRegistry.h` currently registers five distinct definitions:

1. SMA — Simple Moving Average.
2. EMA — Exponential Moving Average.
3. WMA — Weighted Moving Average.
4. HMA — Hull Moving Average.
5. VWMA — Volume Weighted Moving Average.

Each definition declares a stable ID, category, default price pane, price scale, formula version, period parameter, bounds, and output descriptor. SMA defaults to period 20; EMA defaults to 50; WMA/HMA/VWMA default to 20. HMA requires a minimum period of 2; the others require at least 1. All periods are capped at 5,000.

### Calculations

`src/application/MarketTrendIndicators.h` returns generic `IndicatorResult` values with timestamp-aligned `IndicatorOutputSeries`:

- SMA/EMA delegate to the existing deterministic `MarketMovingAverages` implementation.
- WMA uses linearly increasing weights from oldest to newest observation, normalized by the sum of weights.
- HMA uses `WMA(2 × WMA(price, floor(n/2)) − WMA(price, n), floor(sqrt(n)))`. The floor convention is explicit and versioned by the registry's formula version.
- VWMA uses rolling close × volume divided by rolling volume. Missing, non-finite, or negative volume breaks the contiguous calculation run; a full zero-volume window is unavailable rather than divided by zero.
- Warm-up and invalid windows remain unavailable optional values; no zero-filling or forward filling.
- Results snapshot effective parameters, including defaults.
- Market bars must have valid, strictly chronological timestamps. Invalid input returns an explicit status/message.

### Tests authored

`tests/tst_market_trend_indicators.cpp` covers:
- Registry membership for SMA/EMA/WMA/HMA/VWMA.
- WMA known answers and warm-up.
- HMA nested weighted-average known answers and warm-up.
- VWMA volume weighting and missing-volume reset.
- Invalid HMA period rejection.
- Output timestamp alignment.

The new test target is registered in CMake. Tests are authored but not intentionally executed for this slice.

## Known limitations

- The registry currently contains only five definitions, not the 50-entry target.
- No searchable catalog UI or parameter editor yet.
- WMA/HMA/VWMA results are not yet connected to MainWindow controls.
- Only price-pane line outputs are currently integrated into the chart widget.
- MACD, RSI, Stochastic, Bollinger, ATR, OBV, all other planned formulas, separate panes, independent axes, and technical rating are still outstanding.

## Next

Batch 4H-4 should add a searchable indicator catalog and instance configuration UI, then connect WMA/HMA/VWMA to the chart through generic results. In parallel, implement RSI and MACD as the first momentum/oscillator family, including separate pane rendering and multi-output grouping. Continue tracking all 50 definitions individually and do not claim parity early.
