# Batch 4H — Indicator Catalog and Chart-Pane Architecture

**Status:** design baseline for Batch 4H-2 onward; not an implementation-complete feature claim.  
**Branch:** `feature/batch-4h-moving-average-overlays`  
**Date:** 2026-11-30

## 1. Purpose and parity rule

OQT's target is at least **50 distinct, named, selectable technical indicator definitions**. A multi-output indicator counts once: MACD is one indicator, not three; Bollinger Bands is one indicator, not three. A catalog entry is not considered implemented until its formula, input contract, parameters, output series, warm-up, invalid-data behavior, pane placement, and deterministic known-answer fixtures are implemented and reviewed.

This is an independent implementation based on public mathematical definitions and documented behavior. Do not copy Fincept source code, assets, branding, icons, fonts, or Enterprise-only materials.

## 2. Proposed 50-indicator inventory

The following is the target catalog, not a claim that all entries currently exist in OQT.

### Trend and moving averages — 12

| # | Indicator | Outputs | Default placement |
|---:|---|---|---|
| 1 | Simple Moving Average (SMA) | 1 line | Price overlay |
| 2 | Exponential Moving Average (EMA) | 1 line | Price overlay |
| 3 | Weighted Moving Average (WMA) | 1 line | Price overlay |
| 4 | Hull Moving Average (HMA) | 1 line | Price overlay |
| 5 | Volume Weighted Moving Average (VWMA) | 1 line | Price overlay |
| 6 | Double Exponential Moving Average (DEMA) | 1 line | Price overlay |
| 7 | Triple Exponential Moving Average (TEMA) | 1 line | Price overlay |
| 8 | Triangular Moving Average (TRIMA) | 1 line | Price overlay |
| 9 | Kaufman Adaptive Moving Average (KAMA) | 1 line | Price overlay |
| 10 | Zero-Lag Exponential Moving Average (ZLEMA) | 1 line | Price overlay |
| 11 | Ichimoku Cloud | 5 lines/series | Price overlay |
| 12 | Parabolic SAR | 1 point/line series | Price overlay |

### Momentum and oscillators — 16

| # | Indicator | Outputs | Default placement |
|---:|---|---|---|
| 13 | Relative Strength Index (RSI) | 1 line | Oscillator pane |
| 14 | Moving Average Convergence Divergence (MACD) | MACD, signal, histogram | Oscillator pane |
| 15 | Stochastic Oscillator | %K, %D | Oscillator pane |
| 16 | Stochastic RSI | %K, %D | Oscillator pane |
| 17 | Commodity Channel Index (CCI) | 1 line | Oscillator pane |
| 18 | Average Directional Index (ADX) | ADX, +DI, -DI | Oscillator pane |
| 19 | Williams %R | 1 line | Oscillator pane |
| 20 | Momentum | 1 line | Oscillator pane |
| 21 | Rate of Change (ROC) | 1 line | Oscillator pane |
| 22 | Percentage Price Oscillator (PPO) | PPO, signal, histogram | Oscillator pane |
| 23 | TRIX | TRIX, signal | Oscillator pane |
| 24 | Ultimate Oscillator | 1 line | Oscillator pane |
| 25 | Awesome Oscillator | 1 histogram | Oscillator pane |
| 26 | Bull/Bear Power | bull, bear | Oscillator pane |
| 27 | Detrended Price Oscillator (DPO) | 1 line | Oscillator pane |
| 28 | True Strength Index (TSI) | TSI, signal | Oscillator pane |

### Volatility — 8

| # | Indicator | Outputs | Default placement |
|---:|---|---|---|
| 29 | Average True Range (ATR) | 1 line | Volatility pane |
| 30 | Normalized ATR (NATR) | 1 line | Volatility pane |
| 31 | Bollinger Bands | upper, middle, lower | Price overlay |
| 32 | Keltner Channels | upper, middle, lower | Price overlay |
| 33 | Rolling Standard Deviation | 1 line | Volatility pane |
| 34 | Historical Volatility | 1 line | Volatility pane |
| 35 | Chaikin Volatility | 1 line | Volatility pane |
| 36 | Ulcer Index | 1 line | Volatility pane |

### Volume — 8

| # | Indicator | Outputs | Default placement |
|---:|---|---|---|
| 37 | On-Balance Volume (OBV) | 1 line | Volume pane |
| 38 | Accumulation/Distribution Line (A/D) | 1 line | Volume pane |
| 39 | Chaikin Oscillator | 1 line | Volume pane |
| 40 | Money Flow Index (MFI) | 1 line | Oscillator pane |
| 41 | Force Index | 1 line | Volume pane |
| 42 | Ease of Movement (EOM) | EOM, signal/average | Volume pane |
| 43 | Volume Rate of Change | 1 line | Volume pane |
| 44 | Price Volume Trend (PVT) | 1 line | Volume pane |

### Price and channel studies — 6

| # | Indicator | Outputs | Default placement |
|---:|---|---|---|
| 45 | Donchian Channels | upper, middle, lower | Price overlay |
| 46 | Supertrend | line + direction state | Price overlay |
| 47 | Traditional Pivot Points | pivot, support/resistance levels | Price overlay |
| 48 | Fibonacci Pivot Points | pivot, support/resistance levels | Price overlay |
| 49 | Camarilla Pivot Points | pivot, support/resistance levels | Price overlay |
| 50 | Linear Regression Channel | center, upper, lower | Price overlay |

**Count:** 12 + 16 + 8 + 8 + 6 = 50 distinct indicator definitions.

## 3. Current chart architecture — source review

Reviewed current `src/app/ResearchChartWidget.h` and `src/app/MainWindow.h` on this branch.

Observed facts:

- `ResearchChartWidget` is a single `QWidget` with Market/Economic modes and custom `paintEvent` rendering.
- Market mode currently paints OHLC candles, volume bars, and the SMA/EMA moving-average overlays.
- `m_overlays` is specifically a vector of `MovingAverageSeries`; it is not yet a generic indicator-output model.
- Price and volume are drawn in one widget; volume is allocated a lower strip of the same chart area.
- There is no generic multi-pane model, per-pane independent scale, indicator catalog/registry, or common output-series contract yet.
- Economic mode uses a separate time-series path and should remain unaffected by market-indicator pane work.
- The widget currently aligns overlays by vector index against market bars. The future contract must make timestamp alignment explicit and validate it rather than silently trusting mismatched lengths.

## 4. Required target model

Introduce application/domain-level contracts, not calculation logic embedded in the Qt widget:

### 4.1 Indicator definition and configuration

Each definition should provide:

- Stable machine ID and user-facing display name.
- Category and default pane/placement.
- Parameter schema: name, type, default, min/max/step, validation message.
- Required market inputs (close, high/low, open, volume, prior close, or prior session data).
- Output descriptors with stable output IDs, labels, units/scale hints, and render style.
- Formula/version identifier for reproducibility.

The registry is metadata only. It must not execute formulas or perform provider/database access.

### 4.2 Calculation contract

A calculation request receives a bounded, chronologically ordered bar sequence plus validated parameters and returns:

- One result object per indicator definition.
- One or more named output series; all output series carry timestamps.
- Explicit unavailable values for warm-up and invalid/missing input windows.
- A status describing valid, insufficient-history, invalid-parameter, or partial-data outcomes.
- No sorting, data fetching, persistence, trading signals, or side effects inside pure calculation functions.

Do not assume that every indicator uses close only. High/low/volume/session-aware formulas must declare their dependencies.

### 4.3 Chart model and rendering

Replace the SMA/EMA-specific chart input over time with generic structures:

- `IndicatorResult`: indicator ID, parameter snapshot, status, output series.
- `IndicatorOutputSeries`: output ID, label, timestamped optional numeric points, render style.
- `ChartPane`: stable pane ID, pane kind, scale policy, ordered series.
- `ChartModel`: market bars, price pane, zero or more indicator panes, volume pane, shared time axis.

Placement rules:

- Price overlays share the price scale only when their units are price-compatible.
- Oscillators and normalized/percentage indicators use separate panes or explicit compatible scale groups.
- Volume series use a volume scale independent from price.
- Multi-output indicators remain grouped under one indicator identity while each output is independently styled.
- Missing values split lines/histograms; never draw across gaps.
- Timestamp alignment must be checked against the chart's canonical time axis. Reject or explicitly mark incompatible/misaligned outputs.
- Pane visibility and scale ranges must be derived from visible finite values only.

### 4.4 UI behavior

- Searchable/category-filtered indicator catalog.
- Add/remove indicator instances; same indicator may be added more than once with different parameters if the UI design permits.
- Per-instance enable/disable and editable parameters.
- Legend displays indicator name, parameters, and output labels.
- Pane collapse/expand and independent scale.
- Clear status for insufficient history or invalid inputs.
- No buy/sell labels, strategy execution, order placement, or wallet mutation as part of indicator rendering.

## 5. Delivery sequence

1. **4H-1 (current foundation):** SMA/EMA calculation and price overlay; compile-test issue corrected in source, full verification deferred.
2. **4H-2:** generic timestamped output-series and indicator-result contracts; retain SMA/EMA behavior through an adapter; define pane model without implementing all 50 formulas.
3. **4H-3:** trend averages and price-channel calculations using the generic contract.
4. **4H-4:** momentum and oscillator calculations plus independent oscillator panes.
5. **4H-5:** volatility and volume calculations plus independent scales.
6. **4H-6:** catalog/UI configuration, full 50-entry parity inventory, deterministic fixtures, and source-to-feature traceability.

The exact split may be adjusted only after a focused source audit; do not expand scope by implementing formulas before their input/warm-up contracts are specified.

## 6. Verification and safety boundaries

- Tests are authored as part of each slice but full execution remains deferred until after Batch 6, per the agreed project testing sequence.
- A push-triggered Actions run #877 failed in the Build step due to a Qt test lookup requiring `Q_OBJECT` on `ResearchChartWidget`; the test was corrected in commit `664054103c63cd23117505102bb619e9ce3c778f`. No rerun or passing build is claimed.
- Do not ask for manual X230 terminal testing before Batch 6.
- No PR merge without explicit approval.
