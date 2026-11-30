# Open Quant Terminal — Six-Batch Execution Plan

- Date: 2026-11-29
- Product target: Full Feature Edition first; Lite Edition only after the full-feature baseline is stable and measured.
- Planning basis: accepted OQT architecture P-ARCH-01 through P-ARCH-07 and the full-feature roadmap in `docs/ROADMAP.md`.
- Delivery policy: complete cohesive vertical slices, keep PRs Draft until review-ready, verify exact PR heads with Linux/GitHub CI, and never merge without explicit maintainer approval.

## Six-batch sequence

| Batch | Scope | Exit gate |
|---|---|---|
| 1 | Explorer & Data Interaction | Typed query specs, application read boundary, filters/sorts, bounded-memory CSV export, independent column visibility and range selection. Implementation and exact-head Linux/GitHub CI accepted on 2026-11-29. X230 GUI/runtime/database/performance validation deferred to release-candidate verification. |
| 2 | Market Data Infrastructure | Canonical instrument identity and provider-symbol mapping; provider capability catalog and provider-neutral market-data port; bounded resilient request execution; incremental historical refresh; safe SQLite schema migration and integrated mock-provider tests. |
| 3 | Economic Data & Macro Research | Multi-provider economic dataset discovery/ingestion; canonical units, frequency, geography, vintage/revisions and provenance; macro calendar/event model; cross-provider quality and normalization. |
| 4 | Advanced Charting & Technical Analysis | Reusable chart/time-range/indicator contracts; technical indicators and overlays; multi-series comparison; deterministic calculations and chart interaction tests. |
| 5 | Portfolio, Watchlist & Risk Analytics | Local watchlists and alerts; portfolio ledger/import; positions/lots/transactions; valuation, allocation, returns, drawdown, correlation and risk analytics with reconciliation tests. |
| 6 | Quantitative Research & Backtesting | Strategy specification; point-in-time data snapshots; event/time-series alignment; deterministic backtesting; fees, spread, slippage, fills and position sizing; risk/performance metrics; walk-forward and Monte Carlo research. |

## Cross-cutting roadmap alignment

- R0 governance (license, provider/data terms, provider registry metadata, build documentation and CI governance) remains a prerequisite for public distribution and adding new external providers. Batch 2 does not add another live provider until its licensing/terms are reviewed.
- Existing R1 Explorer workflows are the foundation and are covered by Batch 1.
- R2 market workspace/watchlist/dashboard work is sequenced into Batch 5 where it depends on portfolio/watchlist/risk workflows; simple market data views remain available from Batch 1.
- R3 macro/economic work maps to Batch 3.
- R4 equity research/screening remains a follow-on parity slice after the six core batches unless it is explicitly included in a later approved expansion.
- R5 portfolio analytics maps to Batch 5.
- R6 derivatives/fixed income and R8 news/alternative intelligence are follow-on parity domains, not silently folded into the six core batches.
- R7 backtesting maps to Batch 6.
- R9 Python/AI/MCP remains optional and isolated; it is not a prerequisite for core workflows.
- R10 workspace/connectors/packaging is a cross-cutting hardening track.
- R11 live execution remains a separately gated high-risk milestone and is not part of the six-batch core.
- R12 Lite Edition follows only after full-feature stability and measured profiling.

## Batch 2 detailed scope

### 2A — Instrument Master and identifiers
- Stable canonical instrument identity independent of ticker/provider symbol.
- Typed metadata and provider-specific identifiers/mappings with exchange/market context where available.
- Application-facing query/repository contract.
- Transactional SQLite migration from schema v1; preserve existing series and OHLCV rows.

### 2B — Provider capability catalog and application port
- Provider descriptors for supported operations, asset classes, intervals, auth requirement and availability.
- Separate provider discovery/capability metadata from response-normalization adapters.
- Provider-neutral market-data application boundary; Yahoo remains the first production adapter.
- Fake provider contract tests prove a second adapter can be registered without changing application orchestration.

### 2C — Resilient request execution
- Bounded retries only for explicitly transient network failures and HTTP 429/5xx.
- Respect valid Retry-After; no retries for invalid requests or permanent 4xx.
- Preserve request IDs, cancellation, timeout, structured error classification and secret-safe diagnostics.
- No unbounded concurrency, retries or GUI-thread blocking.

### 2D — Incremental historical refresh
- Plan refresh windows from persisted coverage/latest timestamp with configurable overlap for provider corrections.
- UTC boundaries and explicit interval/range validation.
- Idempotent persistence through existing upsert semantics.
- Structured refresh outcome with only measurable counts, warnings, provenance and quality.

### Batch 2 exclusions
- No additional live provider before terms/licensing review.
- No streaming WebSocket/tick/order-book feeds.
- No technical indicators or advanced charting (Batch 4).
- No watchlist/dashboard/portfolio UX (Batch 5).
- No broker connectivity, order placement, wallet mutation, new server database, microservices or Python worker.

## Global definition of done

- Source audit and scope/acceptance criteria recorded before implementation.
- Cohesive, reviewable PRs with explicit dependency bases.
- Deterministic unit, storage, provider-contract and integrated mock tests; no live credentials in ordinary CI.
- Exact-head Linux/GitHub Push and Pull Request workflows pass.
- Notion Progress Log, Development Tracker, Architecture/Decision Log and Testing pages updated with evidence.
- Known limitations stated explicitly; no claim of feature parity without demonstrated workflows.
- PRs remain unmerged until explicit maintainer approval.
- One integrated X230 build/CTest/GUI/database/performance verification cycle after Batch 6 or at release-candidate stage.


## 21. Batch 4H — Market Technical Indicators & Overlays

- Batch 4H source audit was recorded on `planning/batch-4h-market-indicators-audit` in `docs/implementation/BATCH_4H_MARKET_INDICATORS_AUDIT.md`; maintainer approved the SMA/EMA-only scope on 2026-11-30.
- Implementation branch: `feature/batch-4h-moving-average-overlays`, stacked on the approved audit branch and Batch 4G implementation baseline.
- Added pure application-level SMA/EMA calculations over canonical market close values, bounded periods 1..5,000, timestamp-aligned optional outputs, explicit warm-up, non-finite gap reset, and EMA SMA-seed convention.
- Added configurable SMA/EMA overlays to Market Explorer and ResearchChartWidget; defaults SMA 20 and EMA 50, both disabled until selected. Period changes and enable/disable actions recalculate from the independent chart query.
- Added known-answer calculation tests, warm-up/missing-value/invalid-period tests, chart overlay lifecycle coverage and UI control regression coverage. Registered `tst_market_moving_averages` in CMake.
- No trading signals/orders, RSI/MACD/Bollinger/ATR, multi-instrument overlays, providers/live feeds, schema migration or third-party dependencies.
- Implementation documentation: `docs/implementation/BATCH_4H_MARKET_INDICATORS_IMPLEMENTATION.md`.
- Current state: implementation and tests authored; no build, CTest or CI has been run. Per maintainer policy, testing remains deferred until after Batch 6. Do not claim verified.
- No implementation PR opened yet to avoid triggering CI before the agreed verification phase. No PR merged.


## 22. Batch 4G static review and expanded Batch 4H parity target

- Static review of Batch 4G source confirms independent Market/Economic chart date controls, fresh query specifications, ascending timestamp/period sort, market UTC half-open date boundaries, inclusive economic period boundaries, offset 0, 5,000-row cap, visible truncation/quality states, provenance and use of application query ports. No source-level blocker identified.
- Batch 4G tests are authored but not executed; no build/CTest/GUI/X230 verification is claimed. Testing remains deferred until after Batch 6.
- The existing Batch 4H SMA/EMA implementation is only an initial slice and is not Fincept parity. Revised target is at least 50 named selectable indicators, with grouped categories, multi-output indicator models, overlay and separate oscillator/volume panes, configurable parameters, explicit warm-up/missing-data semantics and deterministic tests.
- Public Fincept FAQ advertises 50+ indicators; its public EquityTechnicalMath header exposes at least 20 named calculation families. See `docs/implementation/BATCH_4G_STATIC_VERIFICATION_AND_4H_FINCEPT_PARITY.md` for source evidence and proposed 4H-1 through 4H-5 sequence.
- Preserve independent implementation and licensing boundaries; do not copy Fincept source, assets, branding or Enterprise-only materials.

## 23. Batch 4H-2 — generic indicator contracts and chart-series adapter

- Added application-level metadata for 5 indicator categories, 4 pane kinds, scale policies, series render styles, parameter schemas and multi-output definitions.
- Added instance configuration, timestamped optional-value output points, output-series descriptors, calculation result/status and explicit ChartModel price/indicator/volume panes.
- Validation rejects malformed definitions, invalid parameters, duplicate/undeclared/missing outputs, non-finite values not represented as unavailable, non-chronological chart axes and timestamp/length mismatches.
- ResearchChartWidget now stores price overlays as generic IndicatorOutputSeries. Existing SMA/EMA outputs are adapted to that representation, retaining current UI behavior. A generic price-series setter validates exact timestamp alignment and leaves existing overlays untouched on invalid input.
- Added tests for contract validation and chart timestamp alignment. They are authored, not intentionally executed for this slice.
- Detailed record: `docs/implementation/BATCH_4H_2_GENERIC_INDICATOR_CONTRACTS.md`.
- Workflow #881 was an automatic push-triggered run on earlier documentation commit `1433f9b`; it passed Configure, Build and CTest, but does not verify this 4H-2 code. Do not describe this slice as runtime-verified. Full verification remains deferred until after Batch 6.
- Next slice: build the indicator registry and implement WMA/HMA/VWMA with known-answer fixtures, then expand multi-output momentum calculations and pane rendering. Keep the 50-indicator parity goal as an explicit checklist; do not claim feature parity until implementation and verification are complete.

## 24. Batch 4H-3 — initial trend indicator registry and formulas

- Registry definitions now cover SMA, EMA, WMA, HMA and VWMA, each with stable ID, category, default pane/scale, formula version, period default, validation bounds and output descriptor.
- Generic calculation service returns timestamp-aligned IndicatorResult/IndicatorOutputSeries; SMA/EMA adapt existing calculations, while WMA/HMA/VWMA are independently implemented.
- Formula contracts: WMA linearly weights newest samples highest; HMA uses nested WMA with floor(n/2) and floor(sqrt(n)); VWMA uses close-volume weighted sums and resets warm-up across missing, non-finite or negative volume. No zero-fill/forward-fill.
- Effective parameters including defaults are recorded in the result snapshot. Invalid parameters and non-chronological timestamps return explicit statuses.
- Added `tst_market_trend_indicators` with known-answer fixtures and registered it in CMake. Not intentionally executed as part of this implementation slice.
- Added master public Fincept parity inventory: `docs/implementation/FINCEPT_OPEN_SOURCE_FEATURE_PARITY_MATRIX.md`. This tracks the broader terminal surface separately from the 50-indicator count and distinguishes public open-build capabilities from private Enterprise features.
- Five named indicators are now in the registry/calculation layer. UI selection and WMA/HMA/VWMA chart integration remain outstanding; this is not parity completion.
- Next: catalog UI and parameter editing; then RSI/MACD and multi-output oscillator panes. Continue auditing the broader terminal feature matrix in parallel.


## 25. Batch 4H-4A — RSI/MACD calculation foundation

- Added RSI and MACD registry definitions with explicit parameter bounds, pane/scale metadata, formula versions and output descriptors.
- Added `MarketMomentumIndicators`: Wilder RSI, EMA-based MACD, signal EMA and histogram. Missing/non-finite closes break contiguous runs; outputs remain timestamp-aligned and warm-up values unavailable.
- Added deterministic test source for RSI rising-series answer and warm-up, MACD multi-output alignment and invalid fast/slow ordering. Tests have not been executed.
- No UI catalog integration, oscillator pane rendering, histogram renderer or parity claim in this slice.
- Runtime/build/CTest/CI intentionally deferred until after Batch 6. Do not ask the maintainer to run X230 tests before that gate.
- Detail: `docs/implementation/BATCH_4H_4_MOMENTUM_INDICATORS.md`.


## 26. Batch 4H-4B — Indicator catalog and multi-pane chart integration

- Registry-driven indicator selection and parameter form generated from definition metadata.
- Multiple active indicator instances, per-instance enable/disable and remove controls.
- Trend and momentum calculation dispatcher integrated into Market Explorer; legacy SMA/EMA controls preserved.
- RSI/MACD rendered in separate oscillator panes; MACD histogram bars and MACD/signal lines share a pane. Fixed RSI scale 0–100; MACD independent zero-centered scale.
- Added UI catalog, dispatcher and chart pane test sources. Tests authored only; not intentionally run. No build/CTest pass is claimed.
- In-place parameter editing, pane reorder/visibility/resize, area/step/point styles and remaining 50+ catalog definitions are future work.
- Verification remains deferred until after Batch 6. Detail: `docs/implementation/BATCH_4H_4B_INDICATOR_CATALOG_AND_PANES.md`.
