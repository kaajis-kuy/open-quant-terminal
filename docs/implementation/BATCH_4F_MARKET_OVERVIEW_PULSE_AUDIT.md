# Batch 4F — Market Overview & Market Pulse: Source Audit

- Audit date: 2026-11-30
- Baseline: accepted Batch 4E documentation HEAD `3b18d98fa4e3b4b560795e95ed9ff98307f70b66`.
- Audit branch: `planning/batch-4f-market-overview-audit`.
- Roadmap mapping: R2 — Shared research UI and market workspace.
- Status: source audit and implementation proposal; no feature implementation has started.
- Dependency: maintainer accepted Batch 4E on 2026-11-30. PR #31 remains Draft/Open/Unmerged; this audit branch is stacked on its exact accepted HEAD.

## 1. Objective

Audit the remaining R2 market overview and market-pulse gap, then propose a bounded local-first dashboard capability that summarizes persisted market data across multiple instruments. The objective is a more useful terminal overview without implying live quotes, broad market coverage, or unsupported FX access.

FX rates are explicitly assessed as a separate data-coverage question. Do not add an FX provider or claim FX capability until source documentation, access terms, attribution, rate limits, and redistribution/storage rights are reviewed.

## 2. Verified OQT foundations

### 2.1 Canonical market identity and data

- `src/core/data/CanonicalInstrument.h` defines application-owned instrument identity, asset class, symbol, name, exchange MIC, currency, country, active state, and provider identifiers.
- `src/core/data/MarketData.h` defines a provider-neutral `CanonicalMarketSeries` keyed by provider, canonical instrument ID, provider symbol, and interval. Its bars are OHLCV with optional adjusted close and volume; provenance and quality are retained.
- `src/core/data/CatalogData.h` exposes local catalog entries with provider/instrument/interval, currency, candle count, latest candle time, source URL, retrieval time, quality and partial/truncated flags.
- `src/core/storage/SqliteMarketDataStore.h` supports bounded series reads, range reads, deterministic pages, typed explorer queries, instrument resolution, and local persisted-catalog listing. Market schema is currently version 3 after the accepted watchlist/alerts work; avoid a migration unless a concrete requirement proves it necessary.
- The catalog lists persisted provider/instrument/interval combinations only; it does not discover remote instruments or guarantee fresh data.

### 2.2 Application and provider boundaries

- `src/application/DataExplorerQueries.h` exposes `MarketExplorerQuery` for one provider/instrument/interval at a time, with bounded query pages.
- `src/application/CatalogQueries.h` exposes bounded `MarketInstrumentCatalogQuery`.
- `src/application/MarketDataProviderPort.h` currently defines historical market-data fetch requests and completion results; it is not a quote/streaming API.
- `src/application/ProviderCatalog.h` describes provider operations, asset classes, intervals and availability separately from adapter registration.
- `src/app/AppCompositionRoot.cpp` registers Yahoo Finance as the current market provider with operation `historical_ohlcv`, asset classes `equity`, `etf`, and `index`, and intervals `1d`, `1wk`, `1mo`.
- `YahooFinanceAdapter` normalizes the Yahoo chart response into OHLCV bars and records source/retrieval provenance. `YahooMarketDataProvider` implements the historical-data port.
- No current application read model provides a cross-instrument market overview or a dedicated market-pulse snapshot. Existing explorer query contracts are single-series.

### 2.3 Existing UI

- `DashboardPanel` currently presents Market Catalog, Market Chart, Watchlists and Local Alerts in native Qt dock panels.
- Its LOCAL TAPE derives last stored close and percentage change from persisted candles; tooltips identify provider, instrument, interval and UTC candle timestamp.
- Dashboard status explicitly communicates local SQLite / no network / manual refresh semantics.
- `ResearchChartWidget` displays one OHLCV series or economic observations; it is not a cross-instrument market overview model.
- The existing MainWindow Market Explorer remains a single-series research workflow. No existing UI path should be expanded to access SQLite or provider clients directly.

## 3. Findings and constraints

1. **Local overview is feasible:** canonical instrument identity, local catalog metadata, historical bars, provenance, and query boundaries already exist.
2. **Cross-instrument query is missing:** current `MarketExplorerQuery` is single-series. A new application-level read model/use case is needed to aggregate a bounded set of selected/persisted instruments without exposing the store to UI.
3. **Freshness must be explicit:** `latestCandleAt` and `retrievedAt` are distinct. A market overview must show both candle time and retrieval time, and must never label historical stored data as live.
4. **Coverage is user/data dependent:** empty, stale, partial, failed, and unavailable series must remain distinct; missing values must not be converted to zero or silently omitted from coverage counts.
5. **Provider coverage is narrow:** Yahoo is currently declared only for historical OHLCV on equity/ETF/index instruments. Its API is unofficial and should not be represented as a guaranteed production feed.
6. **FX is not currently declared:** no provider descriptor advertises FX asset class or FX-rate operation. FX support is deferred pending a separate official-source and rights review.
7. **No automatic activity:** no polling, timers, automatic refresh, websocket/tick feeds, background network activity, or external notifications are included in this proposal.
8. **No new infrastructure:** keep the modular monolith, Market/Economic SQLite separation, application read boundary, and local QSettings/UI preferences. No server database, schema migration, Python worker, microservice, or third-party dependency is justified by this audit.

## 4. Recommended bounded implementation scope

### 4F — Local Market Overview & Pulse

1. Add an application-level `MarketOverviewQuery` (name provisional) that produces a bounded, deterministic read model for a selected set of canonical instruments using existing application query/read contracts.
2. For each instrument, expose only supported facts derivable from persisted bars: latest stored close, previous close, absolute/percentage change when mathematically valid, bar timestamp, retrieval timestamp, provider, interval, currency, quality/partial state, and coverage/error status.
3. Make the instrument selection deterministic and user-controlled or derived from a bounded local watchlist; do not infer a universal market benchmark list or invent missing data.
4. Add a dedicated Market Overview dashboard panel or a clearly scoped extension to the existing dashboard, reusing native dock workspace patterns. Do not duplicate existing LOCAL TAPE functionality without a concrete user-facing distinction.
5. Show honest empty/stale/partial/unavailable states, per-series provenance, and an explicit persisted-data-only / not-live indicator.
6. Keep refresh manual and reuse the existing refresh task boundary only if the user explicitly requests a refresh; the overview query itself must remain read-only and network-free.
7. Add deterministic unit, application, storage integration and UI tests for multiple instruments, missing series, stale/partial quality, invalid/zero previous close, timestamp provenance, bounded result count, ordering and degraded Market module behavior.

### Explicitly deferred

- FX rates and currency conversion until an approved provider/source and terms audit.
- Live quotes, streaming, WebSockets, intraday polling, market breadth from unsupported sources, global indices coverage claims.
- Additional external market providers, remote symbol search, broker connectivity, orders, wallet operations, trading signals, or portfolio valuation.
- New schema migration unless audit during implementation identifies a specific persisted field/query requirement that cannot be met from current schema.
- Multi-profile workspace/layout redesign, command palette, AI/agent features, cloud sync, and Lite-specific optimizations.

## 5. Proposed acceptance criteria

- Overview is assembled exclusively through application use cases/read models; UI has no direct SQLite/provider-client access.
- Query is deterministic, bounded, and local-only; no network is used by the overview read path.
- Each displayed value can be traced to a canonical instrument, provider, interval, stored candle timestamp, retrieval timestamp, and quality state.
- Percentage change is omitted with an explicit unavailable reason when the previous close is missing, zero, non-finite, or otherwise invalid.
- Missing/stale/partial/empty series are represented honestly; no fabricated fallback values.
- Manual refresh remains an explicit user action and does not run on startup or periodically.
- Existing Dashboard docks, Market Explorer, Economic Explorer, Macro Calendar, Watchlists and Local Alerts regressions remain green.
- Exact-head Push and PR CI pass Configure, Build and CTest.
- Update the roadmap, Batch 4 plan, and all five Notion project pages with exact implementation/test evidence at later milestones.
- PR remains Draft/Open/Unmerged unless the maintainer separately authorizes merge.

## 6. Risks and open decisions

- **Instrument selection:** decide whether the overview uses a user-selected subset, watchlist, or both. Recommendation: support one bounded selected set first; watchlist integration may be a later additive convenience.
- **Scale/performance:** avoid one unbounded full-series load per instrument. Use a small bounded latest-bars read contract or a bounded query per instrument; benchmark and cap the maximum number of overview instruments.
- **Data freshness:** daily/weekly/monthly bars are not real-time. UI copy and timestamps must make this clear.
- **FX rights and coverage:** do not add FX until source policy and data terms are documented. Yahoo's existing historical OHLCV declaration is not sufficient evidence for an FX product commitment.
- **Market schema:** current schema version is 3. Prefer read-only reuse; if a migration becomes necessary, provide a forward-only transactional migration with preservation tests and justify it in a separate implementation review.

## 7. Recommendation

Approve a narrow **local persisted-data Market Overview & Pulse** increment as Batch 4F. Keep FX out of implementation until an independent source/terms audit passes. The work should add a cross-instrument application read model and a single dockable overview panel, while retaining the existing terminal architecture and honest historical-data semantics.

This document is a source audit and proposal only. It does not authorize code changes. Await explicit maintainer approval before implementation.
