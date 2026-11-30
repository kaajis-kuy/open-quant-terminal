# Batch 4G Static Verification & Batch 4H Fincept Indicator Parity Gap

Date: 2026-11-30
Review branch: `feature/batch-4h-moving-average-overlays`
Batch 4G implementation branch: `feature/batch-4g-chart-time-range`
Batch 4G baseline: `99e35cfd51bcedaf0cfe9928c3eecc560c82bc79`

## 1. Batch 4G static verification

Scope reviewed: `MainWindow.cpp`, `MainWindow.h`, `ResearchChartWidget.h`, `ExplorerQuerySpecification`/SQL query builder behavior and `tst_main_window.cpp` on the Batch 4G implementation branch.

### Source-level checks

| Requirement | Source finding | Static result |
|---|---|---|
| Chart date controls separate from table filters | Dedicated Market and Economic date controls and Apply handlers construct fresh specifications | Pass |
| Independent table pagination | Chart query sets `offset=0`, `pageSize=5000`; table query uses its own 200-row page and offset | Pass |
| Independent table sorting | Chart query explicitly sorts timestamp/period ascending | Pass |
| Market date boundary | UTC `[fromDate 00:00, day-after-toDate 00:00)` | Pass |
| Economic date boundary | Inclusive `period >= fromDate` and `period <= toDate` | Pass |
| Bounded result size | Chart request is capped at 5,000 rows | Pass, bounded |
| Truncation visibility | `hasMore` or quality truncation maps to `Truncated` status | Pass |
| Empty/unavailable/partial quality | Empty and unavailable have explicit UI messages; `qualityText` distinguishes Partial/Failed/OK | Pass |
| Provenance/coverage | Status includes returned first/last coverage, retrieval time and source URL when available | Pass |
| Application boundary | Query goes through `MarketExplorerQuery`/`EconomicDataExplorerQuery`, not direct UI-to-SQL/provider calls | Pass |
| Test intent | Regression test asserts query sizes, offsets, ascending sort, date operators/bounds and independent table paging | Authored; not executed |

### Review limitation / follow-up

- The 5,000-row cap is intentionally bounded. When `hasMore` is true, the UI correctly labels the returned series Truncated; users should narrow the date range to inspect a complete interval. The current query's ascending order means a truncated result contains the earliest 5,000 rows in the selected range, not a rolling latest-5,000 window. This is acceptable only while the Truncated state remains visible and documented; a later UX improvement may offer an explicit sampling/aggregation or latest-window policy.
- The regression test checks that table Next does not change chart query parameters and that Apply issues a fresh chart query. Static review confirms fresh specifications do not copy table filters or sorting.
- This is not runtime verification. No Configure, Build, CTest, GUI or X230 run was performed. Project policy defers all test execution until after Batch 6.

**Static conclusion:** no source-level blocker was identified in the reviewed Batch 4G chart-range implementation. Batch 4G is *statically reviewed*, not test-verified or release-accepted.

## 2. Fincept indicator parity evidence

Public Fincept sources reviewed:

- Official Fincept FAQ currently advertises **50+ technical indicators**, including RSI, MACD, Bollinger Bands, SMA, EMA, Stochastic, ATR, across timeframes and interactive charts.
- Public open-source `EquityTechnicalMath.h` exposes at least 20 named calculation families: SMA, EMA, WMA, HMA, VWMA, RSI, MACD, Bollinger Bands, Stochastic, Stochastic RSI, CCI, ADX (+DI/-DI), ATR, Awesome Oscillator, Momentum, Williams %R, Ultimate Oscillator, Bull/Bear Power, Ichimoku Base, and OBV. Multi-output families produce more than one plotted series.
- The repository's public `EquityTechnicalMath.cpp` documents oldest-first, input-aligned output and NaN for warm-up/missing values, and includes a two-group technical rating (moving averages vs oscillators).
- Fincept MCP documentation also mentions a 201-indicator Technicals engine and 61 candlestick patterns. That is a separate broader engine capability and must not be confused with the public chart indicator count of 50+ or assumed to be the same open-build chart UI scope.

Sources:
- https://platform.fincept.in/faq
- https://github.com/Fincept-Corporation/FinceptTerminal/blob/main/fincept-qt/src/services/equity/EquityTechnicalMath.h
- https://github.com/Fincept-Corporation/FinceptTerminal/blob/main/fincept-qt/src/services/equity/EquityTechnicalMath.cpp
- https://github.com/Fincept-Corporation/fincept-mcp-docs

## 3. OQT parity target revision

The current Batch 4H SMA/EMA work is only the first indicator foundation. It does **not** meet Fincept-like indicator breadth.

Recommended acceptance target for OQT Full Feature Edition:

1. Catalog at least **50 selectable technical indicator definitions**. Count a named indicator once; do not inflate the count by counting MACD line/signal/histogram or Bollinger upper/middle/lower as separate indicators.
2. Organize indicators into Trend/Moving Average, Momentum/Oscillator, Volatility, Volume, and Price/Channel categories.
3. Include at minimum the 20 publicly identified Fincept calculation families above, after independently implementing and validating each formula.
4. Include multi-output contracts for MACD, Bollinger Bands, Stochastic, Stochastic RSI and ADX; do not flatten related output lines into unrelated indicator entries.
5. Support overlay indicators on the price pane and oscillator/volume indicators in separate panes with independent scales.
6. Per-indicator parameter configuration, defaults, validation, enable/disable, legend/name, and explicit warm-up/missing-data behavior.
7. Shared chart timeframe/range query, chronological alignment, bounded data, provenance/quality visibility, and deterministic known-answer tests.
8. Technical rating (MA and oscillator groups) and candlestick patterns are separately scoped follow-up features; do not count them toward the 50 indicator definitions unless implemented as actual indicator entries with a documented contract.

### Proposed implementation sequence

- 4H-1: stabilize current SMA/EMA contracts and chart overlay rendering.
- 4H-2: trend averages and price channels (WMA, HMA, VWMA, Ichimoku components, Donchian/Keltner where specified).
- 4H-3: momentum/oscillators (RSI, MACD, Stochastic, Stoch RSI, CCI, ADX/DIs, Williams %R, Momentum, Ultimate Oscillator, Awesome Oscillator, Bull/Bear Power).
- 4H-4: volatility and volume (ATR, Bollinger, standard deviation/range measures, OBV and volume-derived measures).
- 4H-5: catalog, pane/scale interactions, technical rating and final parity inventory to reach at least 50 named definitions.

Each formula needs a source/reference, input contract, parameter defaults, output count, warm-up rule, missing/non-finite rule, deterministic fixtures, and UI/pane placement. Do not copy Fincept code, assets, branding or proprietary Enterprise-only materials; implement independently from public formula definitions and documented behavior.

## 4. Current OQT status

- Batch 4G: source-level static review completed; execution of tests deferred until after Batch 6.
- Batch 4H: SMA/EMA initial slice authored on `feature/batch-4h-moving-average-overlays`; this is not yet 50+ parity.
- No PR opened for the 4H implementation and no merge performed.
- No build or test result is claimed.

## 5. CI compile failure triage (2026-11-30)

A push-triggered GitHub Actions run (#877, commit `058192cd0d4decedc0fe35b85dc90ceeac83db43`) reached the Build step and failed while compiling `tests/tst_main_window.cpp`. The failing expression used `findChild<oqt::app::ResearchChartWidget*>()`, but `ResearchChartWidget` intentionally has no `Q_OBJECT` macro. Qt's typed `findChild<T>()` requires that macro on the requested type.

Correction committed as `664054103c63cd23117505102bb619e9ce3c778f`: locate the child as `QWidget*`, assert it exists, then use a checked-by-test-tree `static_cast` to the concrete widget type. This avoids adding unnecessary Qt meta-object machinery to a simple custom widget.

The failed run's Configure step succeeded; Build failed; Run tests was skipped. Other deprecation and ignored-`nodiscard` messages in the log were warnings, not the stopping error. The correction has been statically checked against the exact source diff. No rerun, local build, CTest, or X230 runtime test is claimed; comprehensive verification remains deferred until after Batch 6.
