# Batch 4D — Dashboard Layout & Market Overview: Source Audit

- Audit date: 2026-11-30
- Source baseline: accepted Batch 4C CI-verified HEAD `c75ff1244fa828834964ab5778de92a106dc77c8`.
- Audit branch: `feature/batch-4d-dashboard-market-overview`.
- Roadmap mapping: R2 — Dashboard layout and reusable tiles; market overview/FX/market pulse only where verified data coverage permits.
- Status: source audit prepared; implementation is not authorized until maintainer approves this audit and its scope.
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

## 3. Proposed minimal 4D vertical slice

### Dashboard layout
- Add a dedicated Dashboard workspace entry.
- Add a small, versioned local dashboard layout model with a fixed allowlist of tile types and bounded configuration. Do not implement a generic plugin system or arbitrary serialized widget execution.
- Initial tile set: Market series summary/chart, watchlist summary, and data-availability/catalog summary. Reuse existing application read models and the ResearchChartWidget where appropriate.
- Persist only layout/configuration metadata locally. Do not duplicate Market/Economic observations into a dashboard database.
- Define deterministic default layout, stable tile IDs, ordering, visibility and bounded size/position rules.
- Unknown or invalid tile configuration should be skipped safely and reported without preventing the rest of the application from opening.

### Market overview
- Begin with a local-data overview: counts of stored instruments/series, most recently stored market bars, and a compact view of user-selected/watchlisted instruments where the data exists.
- All values must be computed from application-owned read models/queries over persisted Market data.
- Show explicit empty, partial, stale and unavailable states. Do not label the view "live" unless a later separately approved feature has verified live update semantics.
- FX and market-pulse tiles remain excluded until source coverage, canonical identity, units/currency, freshness and licensing are independently audited.

## 4. Proposed architecture

`Dashboard UI → dashboard application query/layout use cases → Market/Economic read models and local layout repository → existing Market/Economic stores`

- UI receives dashboard view models and command interfaces only.
- Application query results must be bounded and deterministic.
- Market and Economic failures remain independent; a missing Market store must not hide Economic Explorer or Macro Calendar.
- Layout persistence is local configuration, separate from canonical market/economic observation storage unless existing settings infrastructure is proven suitable.
- No background polling, automatic provider refresh, network access during dashboard rendering, or hidden data mutation.

## 5. Required tests

### Domain/application
- Default layout deterministic and stable across runs.
- Layout validation rejects unknown tile types, duplicate IDs, invalid geometry and excessive tile counts.
- Invalid persisted layout degrades safely without blocking startup.
- Dashboard read model correctly distinguishes empty, partial, stale and unavailable data.
- Summary values reconcile exactly with source catalog/read-model fixtures.
- Query limits and ordering are deterministic; no provider/refresh invocation occurs during dashboard load.
- Market and Economic degraded modes remain independent.

### Persistence
- Layout save/load round-trip and version handling.
- Corrupt/unsupported layout configuration is safely rejected or migrated without data loss.
- Atomic writes or transactional persistence as appropriate to the selected existing settings boundary.
- No Market/Economic observation schema migration unless the implementation audit proves it necessary.

### Qt/UI
- Dashboard navigation and default layout render.
- Tile visibility/order changes persist across restart.
- Empty, stale, partial and unavailable states are visible and non-misleading.
- Existing Market, Economic, Macro Calendar and Watchlist workflows remain unaffected.
- No UI path directly accesses SQLite or provider clients.

## 6. Explicit exclusions

- No new market or FX provider, provider credentials or network refresh.
- No real-time quotes, streaming feeds, global indices or market breadth claims.
- No AI-generated insights, agent orchestration or news sentiment.
- No external notifications, broker actions, order placement, wallet mutation or live trading.
- No arbitrary plugin framework, microservices, server database or cloud synchronization.
- No Economic database schema change.
- No performance claims for X230 before the integrated post-Batch-6 verification.

## 7. Acceptance gates

1. Maintainer reviews and explicitly approves this audit/scope before implementation.
2. Implementation stays on `feature/batch-4d-dashboard-market-overview`.
3. Update the Batch 4 plan and all five Notion tracking pages at audit, implementation, test and acceptance milestones.
4. Add deterministic domain/application/persistence/UI tests.
5. Exact-head Push and PR CI must pass Configure, Build and Run tests.
6. Final diff audit confirms no provider/network, trading, or unrelated schema scope creep.
7. Keep the PR Draft/Open/Unmerged unless the maintainer separately authorizes otherwise.

## 8. Current status

Batch 4C was explicitly accepted by the maintainer after exact-head GitHub Actions push and PR workflows passed on `c75ff1244fa828834964ab5778de92a106dc77c8`: Linux / Qt 6.8.3 Configure and Build succeeded; CTest 37/37 passed, 0 failed. PR #28 remains Draft/Open/Unmerged.

Batch 4D source audit is prepared on a branch based on that accepted 4C HEAD. No Batch 4D implementation has started. Next action: maintainer approval of this audit and its scope.


## 9. Maintainer approval and visual reference (2026-11-30)

- Maintainer approved Batch 4D and explicitly requested that OQT be made as visually and functionally similar to Fincept Terminal as reasonably possible.
- Fincept reference research: its public architecture describes a native multi-panel workstation with reusable dashboard widgets, screen routing, a theme system, and a dashboard canvas with configurable tiles. OQT adopts these high-level UX patterns while retaining its own code, naming, domain model and modular-monolith boundaries.
- Reference repository: https://github.com/Fincept-Corporation/FinceptTerminal (public open-source edition, AGPL-3.0). No Fincept source code, images, icons, fonts, branding or proprietary Enterprise material is copied into OQT. This is an original implementation based on general interaction patterns; review licensing independently before any future code reuse.
- Initial implementation slice: dark terminal shell, Market Catalog / Market Chart / Watchlists / Local Alerts tiles, manual local-data refresh, persistent tile visibility and ordering, and an explicit local-SQLite/no-network status line.
- Initial grid is a responsive two-column arrangement. Drag-resize, floating/docking panels, named layouts/templates and command palette are follow-up work only if they fit the verified scope and test budget; do not add a third-party docking dependency without a separate audit.
- Data remains read-only by default. Dashboard reads use existing application queries and WatchlistWorkspace; it does not call providers or trigger refresh.
