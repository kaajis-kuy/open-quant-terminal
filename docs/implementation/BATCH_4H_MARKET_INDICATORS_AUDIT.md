# Batch 4H — Market Technical Indicators & Overlays Audit

## Status

Source audit only. No indicator implementation is authorized by this document. This audit is stacked on the Batch 4G implementation branch and uses its latest documentation HEAD as the audit baseline.

- Batch 4G base branch: `feature/batch-4g-chart-time-range`
- Baseline HEAD: `45fa971e1cbad4d01f537c14c0f1ce6127561bea`
- Audit branch: `planning/batch-4h-market-indicators-audit`
- Related chart foundation: `src/app/ResearchChartWidget.h`
- Related market data contract: `src/core/data/MarketData.h`

## 1. Existing source findings

### Chart presentation

- `ResearchChartWidget` is a reusable Qt `QWidget` with custom `QPainter` rendering.
- Market mode draws OHLC candles and a volume region; Economic mode draws numeric observations grouped by series ID.
- The widget currently accepts raw canonical bars or observations directly through `setMarketBars()` and `setEconomicObservations()`.
- There is no separate chart-series/overlay read model, indicator configuration model, or indicator rendering contract.
- Existing chart tests cover empty/clear state, market point counts, invalid/missing economic observations, and mode replacement. They do not cover indicator calculations or overlays.

### Market data contract

- `CanonicalMarketBar` provides timestamp, open, high, low, close, optional adjusted close and optional volume.
- Market series are provider-neutral and carry provenance and data quality.
- Close is available as the initial indicator input; adjusted close is optional and requires an explicit input-selection policy before it can be used.
- No technical-indicator domain or calculation module was found in the inspected source files.

### Application/UI boundary

- Market chart data is loaded through `MarketExplorerQuery`; the UI does not access SQLite stores or provider clients directly.
- Batch 4G gives the chart an independent bounded time-range query, chronological sort and 5,000-row cap.
- Indicator calculation should consume the bounded canonical bar sequence and must not add provider/network calls or bypass the application boundary.

## 2. Gap

The current Market chart renders price candles and volume but cannot calculate, configure, or display technical overlays. There is no documented policy for warm-up periods, missing values, non-finite input, duplicate/out-of-order timestamps, or indicator provenance/configuration.

## 3. Recommended next implementation slice

Implement a small, deterministic **Market Moving-Average Overlay** foundation:

1. Pure calculation functions for Simple Moving Average (SMA) and Exponential Moving Average (EMA) over canonical close prices.
2. Explicit period configuration with validation; no hard-coded trading signal or buy/sell interpretation.
3. Output aligned to input timestamps, with unavailable values during warm-up rather than fabricated zeroes.
4. Deterministic handling of missing/non-finite values and invalid periods; document the EMA seed convention and behavior after missing inputs.
5. Overlay rendering in `ResearchChartWidget`, preserving the existing candle/volume rendering and chart query independence.
6. Unit tests with known-answer fixtures, warm-up boundaries, invalid periods, missing values, and stable chronological alignment.
7. UI tests for enabling/disabling overlays and ensuring chart range reloads update both candles and overlays consistently.

Keep calculation logic outside the Qt widget so it remains reusable by later backtesting/research modules. Reuse Qt/C++ and existing data structures; no new dependency or schema migration is justified by the inspected sources.

## 4. Explicit exclusions

- RSI, MACD, Bollinger Bands, ATR and other indicators (separate follow-up after the moving-average contract is stable).
- Multi-instrument comparison, synchronized cursors, advanced drawing tools and chart annotations.
- Strategy signals, recommendations, order placement, trading automation or wallet actions.
- New providers, live feeds, polling, streaming, network calls or changes to data licensing.
- Python worker, microservices, database migration and third-party charting/indicator dependencies.
- Economic indicator overlays; this slice is Market OHLCV only.

## 5. Acceptance criteria for implementation

- SMA and EMA are deterministic and covered by known-answer tests.
- Every output point is timestamp-aligned with its source bar; warm-up/missing results remain explicitly unavailable.
- EMA initialization and missing-input behavior are documented and tested.
- Invalid periods and non-finite values cannot produce silent NaN/Inf chart coordinates.
- Existing candles, volume, date-range query, provenance and quality status remain intact.
- UI consumes calculated overlay data without taking ownership of calculation algorithms.
- No chart action mutates stored market data or initiates trading.
- Implementation and testing remain subject to the project-wide verification policy; integrated X230 verification stays deferred until after Batch 6.

## 6. Decision required

This document is an audit recommendation, not implementation approval. Request maintainer approval or revisions to the proposed SMA/EMA-only scope before coding. Keep this audit branch and any future implementation PR unmerged until explicit approval.
