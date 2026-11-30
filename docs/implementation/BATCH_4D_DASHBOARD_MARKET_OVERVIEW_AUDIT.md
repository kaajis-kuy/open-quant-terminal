# Batch 4D — Dashboard Layout & Market Overview: Source Audit

- Audit date: 2026-11-30
- Source baseline: accepted Batch 4C CI-verified HEAD `c75ff1244fa828834964ab5778de92a106dc77c8`.
- Audit branch: `feature/batch-4d-dashboard-market-overview`.
- Roadmap mapping: R2 — Dashboard layout and reusable tiles; market overview/FX/market pulse only where verified data coverage permits.
- Status: implementation complete and exact-head CI verified; maintainer accepted Batch 4D on 2026-11-30.
- Dependency: Batch 4A, 4B and 4C accepted. Their PRs remain open/unmerged unless separately authorized.

## 1. Objective

Add a local dashboard workspace that composes a small set of reusable tiles from existing application read models. Establish a minimal market overview using only persisted Market data and existing provider/catalog metadata. Avoid inventing coverage, adding provider calls, or implying a global market snapshot where the local database does not contain one.

## 2. Verified source foundations

### 2.1 UI composition and navigation

- `src/app/MainWindow.h/.cpp` owns the current Qt tabbed workspace and constructs Market Explorer, Economic Data Explorer and Macro Calendar pages.
- MainWindow currently stores page-specific widgets, paging offsets and active query state directly. No generic dashboard-page model or reusable tile host was identified in the inspected MainWindow declarations.
- `src/app/ResearchChartWidget.h` is the extracted reusable chart presentation component from Batch 4A. It already renders Market OHLCV and Economic observations, but is not a general dashboard tile or a market-overview summary component.
- `src/app/WatchlistPanel.h/.cpp` provides the local watchlist and alert UI added in Batch 4C. It is a feature panel, not a dashboard layout engine.
- Existing tables are created by a local helper in `MainWindow.cpp`; no independently reusable table-tile abstraction was found in the inspected UI files.

### 2.2 Application read boundaries and data availability

- `src/application/DataExplorerQueries.h` defines application-facing Market and Economic read models and bounded, paginated query contracts. The UI consumes these abstractions rather than SQLite directly.
- `src/application/CatalogQueries.h` exposes bounded Market instrument and Economic dataset catalogs with search.
- `src/application/ProviderCatalog.h` and `EconomicProviderCatalog.h` expose declared provider capability metadata. These descriptors are not evidence that a provider is currently reachable or that its data is present locally.
- `src/application/WatchlistWorkspace.h` owns local watchlist CRUD and explicit alert evaluation against persisted bars.
- `src/app/AppCompositionRoot.h/.cpp` owns the stores, providers and application services. The composition root is the appropriate place to wire any new read-only dashboard query, while keeping storage/provider classes out of UI.
- Market and Economic data remain in separate SQLite stores. Dashboard aggregation must not merge their persistence or make one module's availability a prerequisite for the other.

### 2.3 Existing coverage limitations

- The available Market read path is keyed by provider, canonical instrument and interval; there is no verified universal market breadth/index/FX snapshot in the current contract.
- Provider capability descriptors are static application metadata. They must not be rendered as live prices, real-time status or complete global coverage.
- The current sources do not justify adding new market providers as part of 4D. Any new provider requires separate terms, attribution, rate-limit, authentication and redistribution review.
- A dashboard built from local persisted data must expose source, instrument, interval, latest stored timestamp and data quality/freshness where available; missing or stale data must remain explicit.

## 3. Implemented 4D vertical slice

### Dashboard layout and panels

- Added original `DashboardPanel` and registered it as the first workspace tab.
- Added four tiles: Market Catalog, Market Chart (local OHLCV), Watchlists and Local Alerts.
- Added a compact `LOCAL TAPE` strip showing latest persisted close and percentage move for up to five series. Tooltips expose provider, instrument, interval and stored UTC timestamp. It is explicitly not a live feed.
- Applied dark terminal styling and manual refresh.
- Persisted tile visibility and ordering locally through QSettings.
- Initial layout is a two-column grid; drag-resize, floating/docking panels, named templates and command palette are not implemented in this slice.
- Source status reports Market and Watchlists availability independently and explicitly labels local SQLite / no network / manual refresh.

### Architecture and safety

- Dashboard reuses `MarketInstrumentCatalogQuery`, `MarketExplorerQuery`, `WatchlistWorkspace` and `ResearchChartWidget`.
- UI does not access SQLite or provider clients directly.
- No provider refresh, network calls, background polling, streaming feed or live quote claims.
- Market and Economic modules remain independent; read-only default is preserved.
- No schema migration, new provider, external notification, broker action, AI/agent, cloud sync or trading behavior was added.

### Fincept design reference / IP boundary

- Maintainer approved the direction and requested an OQT experience as visually and functionally similar to Fincept Terminal as reasonably possible.
- Fincept's public architecture and UI patterns were used only as high-level UX inspiration. OQT implementation is original.
- No Fincept source code, images, icons, fonts, branding or Enterprise-only material was copied. The public Fincept repository is AGPL-3.0; any future source reuse requires separate license review.

## 4. Tests and verification

- Added `tests/tst_dashboard_panel.cpp` and CMake integration.
- Tests cover tile creation, source-status honesty, ticker strip, tile visibility restoration and tile ordering.
- Exact code HEAD: `1f3f844eff178d1320222d8f92851eb5d02ffe80`.
- Push workflow #46361028841: SUCCESS — Linux / Qt 6.8.3 Configure, Build and Run tests.
- PR workflow #46361034531: SUCCESS — Linux / Qt 6.8.3 Configure, Build and Run tests.
- CTest: 38/38 passed, 0 failed. The new `tst_dashboard_panel` passed as test 3/38.
- Both workflows checked out exact HEAD `1f3f844eff178d1320222d8f92851eb5d02ffe80`.

## 5. Acceptance and next increment

- Maintainer explicitly accepted Batch 4D on 2026-11-30 after exact-head CI passed.
- PR #29 remains Draft/Open/Unmerged; no merge was performed or authorized.
- Follow-up candidate: Batch 4E — terminal workspace refinement, beginning with an audit of layout interactions and reusable panel behavior. Drag/resize/docking, named layouts and keyboard/command navigation must be separately scoped and tested; do not introduce a docking dependency without an audit.
- Keep X230 integrated performance profiling deferred until the post-Batch-6 / release-candidate stage.
