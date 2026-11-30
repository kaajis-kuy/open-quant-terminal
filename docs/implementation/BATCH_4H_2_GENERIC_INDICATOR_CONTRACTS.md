# Batch 4H-2 — Generic Indicator Contracts and Price-Series Adapter

**Status:** implementation slice authored; static review completed; runtime verification is not claimed here.  
**Branch:** `feature/batch-4h-moving-average-overlays`  
**Date:** 2026-11-30

## Scope

Create reusable application-level contracts so future technical indicators do not need indicator-specific chart plumbing. Preserve existing SMA/EMA behavior while migrating the chart's internal price overlay representation to generic timestamped outputs.

## Implemented

### Generic indicator metadata and configuration

Added `src/application/TechnicalIndicatorContracts.h` with:

- Indicator categories: Trend, Momentum, Volatility, Volume, PriceChannel.
- Pane kinds: Price, Oscillator, Volatility, Volume.
- Scale kinds: Price, Independent, Volume, Percent, FixedRange.
- Series styles: Line, Histogram, Area, StepLine, Points.
- Parameter definitions with type, default, numeric bounds, and choice values.
- Indicator definitions with stable ID/name, category, pane, scale, parameter schema, output schema, and formula version.
- Instance configuration with per-instance ID, enabled flag, and parameter map.

### Generic calculation output

- `IndicatorPoint` carries timestamp plus optional numeric value.
- `IndicatorOutputSeries` carries stable output ID, label, unit, render style, and aligned points.
- `IndicatorResult` groups one or more output series under one indicator instance and one status.
- Statuses distinguish Ready, InsufficientHistory, PartialData, InvalidParameters, InvalidInput, and CalculationFailed.
- Multi-output definitions remain one indicator identity (e.g. MACD outputs are not counted as separate indicators).

### Chart model and validation

- `ChartModel` now has explicit price and volume panes plus a collection of independent indicator panes.
- Definition validation checks required IDs/names/formula version, non-empty outputs, duplicate IDs, parameter bounds, choice definitions, and defaults.
- Config validation checks numeric finiteness, integer semantics, bounds, boolean/choice types, unknown parameters, and instance identity.
- Output validation requires exact point-count and timestamp equality with the canonical chart axis; the axis must be strictly chronological.
- Non-finite calculated values must be represented as unavailable optional values, not NaN/Inf.
- Result validation checks indicator identity, instance identity, exact output count, declared output IDs, duplicate outputs, and missing outputs.

### Chart integration

- `ResearchChartWidget` stores price overlays internally as generic `IndicatorOutputSeries`.
- Existing `MovingAverageSeries` are adapted into generic output series by the existing `setMarketOverlays` API, preserving MainWindow behavior.
- New `setPricePaneSeries` accepts generic outputs and validates timestamp alignment before replacing the currently displayed overlays. Invalid updates are rejected atomically.
- Economic chart mode remains unchanged.

### Regression tests authored

- `tst_technical_indicator_contracts`: definition validation, duplicate IDs, default and numeric parameter validation, integer/unknown parameter rejection, timestamp alignment, non-finite handling, multi-output validation, and pane defaults.
- `tst_research_chart_widget`: generic price series accepted only when timestamps exactly match the market chart axis; rejected input does not replace existing series.
- CMake registers the new test target and adds the generic contract header to the application and chart-test sources.

## Not yet implemented

- No full indicator registry/catalog UI.
- No generic calculation engine or formulas beyond existing SMA/EMA.
- No oscillator/volatility/volume pane rendering or independent axis rendering yet.
- No parameter editor, indicator search/filter, or legend grouping UI yet.
- No technical rating, candlestick-pattern engine, screener parity, or backtest implementation in this slice.

## Static review notes

- Chart rendering still paints the price overlays as lines; generic style metadata is carried but not yet rendered differently.
- The current widget accepts generic price outputs only. Non-price panes are represented in the model contract and are the next rendering integration stage.
- Output alignment is exact timestamp-based and is no longer silently assumed for the new generic setter.
- Existing moving-average adapter remains compatible with the current UI path.

## Verification policy

The tests are authored but have not been intentionally executed as part of this slice. An earlier push-triggered GitHub Actions workflow #881 ran automatically and completed Configure, Build, and CTest successfully on commit `1433f9b`, which preceded this 4H-2 implementation. It does not verify the code in this document. Do not claim this slice is tested until the post-Batch-6 verification stage runs on the exact final implementation head.

## Next

Batch 4H-3 should implement the indicator registry and a first formula family (WMA/HMA/VWMA) using these contracts, with deterministic known-answer fixtures. After that, build multi-output momentum families (MACD, RSI, Stochastic) and separate oscillator panes. Continue toward the 50-definition catalog; do not report parity until every catalog entry and required UI behavior is implemented and verified.
