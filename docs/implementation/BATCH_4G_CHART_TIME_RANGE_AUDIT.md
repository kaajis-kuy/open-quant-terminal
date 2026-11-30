# Batch 4G — Shared Chart Controls & Time-Range Query Audit

- Date: 2026-11-30
- Audit baseline: accepted Batch 4F documentation HEAD `99e35cfd51bcedaf0cfe9928c3eecc560c82bc79`.
- Audit branch: `planning/batch-4g-chart-time-range-audit`.
- Roadmap mapping: R2 — reusable chart/table/time-range controls.
- Scope: source audit and implementation proposal only. No application code, schema, provider, or UI implementation is included in this audit.

## 1. Audit question

Can OQT provide a proper research chart workflow with first-class time-range selection, while keeping chart data independent from table pagination/sorting and preserving the current application/storage boundaries?

## 2. Existing foundations verified

- `oqt::app::ResearchChartWidget` is a reusable Qt presentation component. It renders persisted market OHLCV as candles with volume and economic observations as time-series lines. It accepts canonical data and does not call providers or storage.
- Market and Economic Explorer already have separate `ExplorerFilterPanel` instances and typed `ExplorerQuerySpecification` contracts. Timestamp/Period comparisons are supported by the generic filter contract; query page size is bounded to 1..5000.
- `MarketExplorerQuery` and `EconomicDataExplorerQuery` accept typed query specifications and return canonical series/dataset read models.
- `SqliteMarketDataStore` exposes `loadSeriesRange` with a half-open UTC interval and an optional maximum bar count, as well as typed `querySeries` and bounded paging.
- The current MainWindow calls `loadMarketTablePage` / `loadEconomicTablePage` and sends that same page's bars/observations to the chart. The page size is shared with the table. Navigating table pages therefore replaces the chart with that page only.
- Market chart input follows the active table query's sort order. A descending timestamp sort can therefore reverse candle order; the chart renderer itself does not normalize or validate chronological order.
- The chart widget has no first-class range selector, custom date controls, zoom/pan, crosshair, synchronized cursor, or explicit chart-level empty/partial/truncated range state. Its market horizontal positions are based on array index rather than timestamp spacing; economic points use dates for x coordinates.
- The current chart tests cover empty state, point counting, missing economic values, and switching chart modes; they do not cover date windows, ordering, truncation, or range-specific UI state.

## 3. Confirmed gaps and risks

1. **Chart/table coupling:** a chart should represent the selected time window, not whichever 200-row table page happens to be visible. Current behavior couples chart state to table pagination.
2. **Ordering:** table sorting is useful for tabular inspection but must not silently reverse the time axis of a chart.
3. **Range discoverability:** generic timestamp/period filters are flexible but are not a clear chart time-range workflow. Users currently have no one-click range presets or dedicated custom start/end controls.
4. **Range semantics:** date/time boundaries must be explicit and consistent (UTC, half-open interval) to avoid inclusive-end ambiguity and local-time errors.
5. **Bounded rendering:** a chart query must have a hard result cap and clearly report truncation/partial data. It must not load unbounded historical data into the widget.
6. **Provider coverage:** a requested range may exceed the persisted data or provider capability. UI must show actual returned coverage and provenance, not imply the provider supplied the entire requested period.
7. **Economic frequency:** daily/weekly/monthly series need calendar-aware range semantics; do not fabricate interpolated observations or treat missing periods as zero.

## 4. Recommended Batch 4G scope

Deliver a cohesive read-only vertical slice:

- Add shared first-class time-range controls for Market and Economic chart views: sensible presets plus a custom start/end range. Keep the exact preset set appropriate to each domain and existing interval/frequency metadata.
- Translate selections into validated UTC/date query boundaries through application query specifications; preserve half-open interval semantics where timestamps are involved.
- Decouple chart data retrieval from table paging. Chart query should return a separately bounded chronological series/read model; table pagination, sort and CSV export must retain their current independent semantics.
- Normalize chart input to ascending time order regardless of table sort. Use timestamps/periods for chart x-axis placement and display a readable time axis where feasible.
- Surface requested range, actual data coverage, source/retrieval provenance, quality, empty/partial/unavailable and truncated states.
- Keep chart rendering local and deterministic; no live polling, streaming or provider call is triggered by changing the chart range. A range change reads persisted data only.
- Reuse existing canonical models, application query boundaries, SQLite stores and Qt components. No schema migration unless source inspection proves an unavoidable persistence gap.

## 5. Explicit exclusions

- No new market/economic provider, FX feed, network request, streaming quote, polling or automatic refresh.
- No technical indicators, drawing tools, multi-chart layouts, comparison overlays, chart scripting or trading actions in this slice; those require separate requirements and audits.
- No third-party chart library unless a later measured need and licensing/build review justify it.
- No change to live-trading, wallet, broker or account-mutation capabilities.
- No Fincept source/assets/branding/fonts copied. Fincept remains a high-level UX reference only.

## 6. Suggested acceptance criteria

- Market and Economic chart views expose clearly labeled presets and a validated custom date range.
- Invalid or reversed custom ranges are rejected without issuing a query.
- Changing chart range does not change table page, table sort, or CSV export scope.
- Chart results are chronologically ordered and independently bounded; a table page change does not replace the chart's selected-range data.
- Market range boundaries are UTC and half-open; Economic date periods are interpreted consistently with their canonical period type.
- Empty, partial, unavailable, stale and truncated conditions are explicit; actual coverage and provenance are visible.
- Deterministic unit, application/storage integration and UI tests cover boundaries, sorting, truncation, empty data and table/chart independence.
- Exact-head Push and PR CI Configure, Build and all tests pass before acceptance.

## 7. Audit conclusion

The codebase already has the essential typed query, persisted range-read and reusable chart foundations. The principal missing workflow is a **first-class, chart-specific range query and control path independent of table paging/sorting**. This is a suitable next R2 slice and can be implemented without a new provider, network activity or schema change if the existing economic query path supports bounded period filtering as expected.

**Recommendation:** approve Batch 4G implementation within the scope and exclusions above. This audit does not authorize implementation; explicit maintainer approval is required.
