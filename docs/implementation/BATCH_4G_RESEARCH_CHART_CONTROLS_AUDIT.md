# Batch 4G — Research Chart Controls Source Audit

- Date: 2026-11-30
- Status: audit only; implementation not started and not authorized.
- Roadmap: R2 — Shared research UI and market workspace.
- Accepted baseline: Batch 4F documentation HEAD `99e35cfd51bcedaf0cfe9928c3eecc560c82bc79` on `feature/batch-4f-market-overview-pulse`.
- Audit branch: `planning/batch-4g-chart-controls-audit`.
- Scope candidate: reusable Market/Economic chart time-range controls and explicit chart viewport/axis behavior. This audit does not authorize implementation.

## 1. Audit objective

Complete the remaining chart usability gap in R2 without replacing the existing application query boundary or introducing a heavy chart dependency. The immediate candidate is a shared, provider-neutral chart control contract for Market and Economic Explorer: common time-range selection, clear chart/table range semantics, predictable axis presentation, and bounded chart reads.

## 2. Files and contracts inspected

- `src/app/ResearchChartWidget.h` — custom Qt Widgets/QPainter chart for Market OHLCV candles/volume and Economic observation lines.
- `tests/tst_research_chart_widget.cpp` — tests empty/clear state, point counts, missing economic values, and mode switching.
- `src/app/MainWindow.h` and `src/app/MainWindow.cpp` — chart ownership and Market/Economic explorer loading.
- `src/application/DataExplorerQueries.h` — application read models and query boundary.
- `src/application/ExplorerQuerySpecification.h` — provider-neutral filter/sort/paging specification.
- `src/app/ExplorerFilterPanel.h` — generic filters including Market Timestamp and Economic Period with comparison operators.
- `src/core/storage/ExplorerSqlQueryBuilder.cpp` — parameterized timestamp/period comparison predicates and stable ordering.
- `src/core/storage/SqliteMarketDataStore.cpp` — bounded query reads; page-size maximum 5,000; range-bounded series loader.
- `CMakeLists.txt` — current chart widget and test target registration.

## 3. Existing capabilities confirmed

- `ResearchChartWidget` is already reusable across Market and Economic domains and has a dedicated test target.
- Market chart renders OHLC candle bodies/wicks and a volume region; Economic chart renders one or more observation series.
- Both modes compute a data-derived vertical min/max range and draw horizontal grid lines.
- Market/Economic query specifications support date/time comparison filters (`>=`, `>`, `<=`, `<`) with ISO timestamp/date validation.
- SQLite query generation binds filter values as parameters, uses stable ordering keys, and supports bounded LIMIT/OFFSET reads.
- Market storage has a dedicated bounded range query accepting UTC lower/upper timestamps.
- Existing query page size is bounded to 5,000 at the application/store boundary; the explorer table page size is 200.

## 4. Confirmed gaps and behavior risks

1. **No chart time-range control.** The chart has no preset or custom date-range API/control. The generic filter panel can express timestamp/period predicates, but it is a low-level query editor rather than a coordinated chart viewport control.
2. **Chart is coupled to table pagination.** `MainWindow::loadMarketTablePage()` and `loadEconomicTablePage()` send the current 200-row page to the chart. Moving to another table page replaces the chart contents rather than keeping a chart for the full selected time range.
3. **No visible x-axis scale or date ticks.** Market candle x positions are evenly spaced by row index; Economic x positions are based on Julian day. Neither mode labels the time axis with readable dates/times.
4. **No explicit viewport/zoom/pan/reset contract.** The widget exposes data setters and clear/count state only; no viewport, visible range, crosshair or user interaction API exists.
5. **Axis behavior is implicit.** Both chart modes auto-fit the vertical range to loaded data; there is no explicit user-facing auto-fit/reset state or manual range contract. Equal min/max values are padded by a fixed 1.0, which may be disproportionate for some instruments/units.
6. **Bounded chart data must be designed explicitly.** A time-range selection can still include more than 5,000 observations. The UI must not silently claim to render all observations if the read is truncated.

## 5. Recommended incremental Batch 4G scope

Implement one focused vertical slice after approval:

- Add a small reusable chart-range value object/contract with validated optional UTC start/end for Market and inclusive calendar-date semantics for Economic observations. Define and test boundary semantics (prefer start-inclusive/end-exclusive internally).
- Add practical presets (e.g. All, 1M, 3M, 6M, 1Y, 5Y) plus a custom range only if the existing Qt date controls can support it cleanly. Do not infer a range when the data has no valid timestamps.
- Keep chart loading independent of table pagination: table remains 200-row paged; chart gets a separate bounded query using the same application query/read-model boundary and the selected range.
- Set an explicit chart maximum (no more than the existing 5,000 query bound in this slice). Surface truncation/partial range state; do not silently downsample or label a partial chart as complete.
- Add readable UTC/date x-axis ticks and an explicit auto-fit Y-axis behavior with safe padding for small/constant/negative values. Defer manual Y-axis ranges, logarithmic scale, multi-pane indicators, drawing tools, crosshair and advanced zoom/pan unless the audit/implementation proves a small safe design.
- Keep Market and Economic semantics separate where their canonical time types differ; share presentation controls where possible, not domain assumptions.
- Preserve the custom Qt painter approach unless measured requirements prove a chart-library dependency is necessary.

## 6. Data and architecture boundaries

- UI must continue to call application query/read models only; no SQLite store or provider client in widgets.
- Reuse `ExplorerQuerySpecification` timestamp/period comparisons and existing bounded query infrastructure where it is sufficient.
- Avoid schema migrations, new provider integrations, network polling/streaming, live quote claims, trading/wallet behavior, AI/agent orchestration and third-party dependencies.
- Do not modify the canonical OHLCV/observation storage schema for chart presentation concerns.
- Export semantics must remain explicit: chart range and CSV/table query range must not silently diverge.

## 7. Proposed acceptance tests

- Range contract rejects invalid/reversed ranges and normalizes Market endpoints to UTC.
- Start-inclusive/end-exclusive boundaries behave identically in Market and Economic query tests.
- Preset range calculations are deterministic with an injected/reference date (no wall-clock dependence in tests).
- Chart receives independent bounded data and is unaffected by table page navigation.
- More-than-limit results produce an explicit truncation indicator/state.
- X-axis labels are monotonic and correctly formatted across short and long ranges, including a single-point range.
- Auto-fit axis handles constant values, negative values, tiny decimal values and non-finite values safely.
- Existing chart mode-switching, empty-state and rendering/widget tests remain green.

## 8. Deferred work

- Full interactive zoom/pan, crosshair, drawing/annotation tools and technical indicators.
- Logarithmic axis and user-defined fixed Y-axis ranges.
- Multi-chart linked cursors, multi-pane layouts and advanced chart templates.
- FX data, new providers, streaming quotes or claims of live market coverage.
- Chart-library migration or dependency addition.

## 9. Decision requested

Approve or revise the proposed Batch 4G scope. No implementation changes have been made. After explicit approval, create a separate implementation branch/PR stacked on the accepted Batch 4F baseline, then verify exact-head Push and PR CI before requesting acceptance.
