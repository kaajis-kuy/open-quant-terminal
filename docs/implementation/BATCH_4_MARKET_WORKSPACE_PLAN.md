# Batch 4 — Shared Research UI & Market Workspace

- Date: 2026-11-29
- Status: Batch 4A accepted; Batch 4B source audit complete; 4B implementation awaits maintainer acceptance.
- Roadmap mapping: R2 — Shared research UI and market workspace.
- Stacked planning branch: `planning/batch-4-market-workspace`.
- Base: Batch 3 accepted branch head `ac127f40eb5e6b6069123950369e51ff57f85377` (documentation/acceptance sync on top of the CI-verified Batch 3 code).
- Batch 3 PR #25 remains Draft/Open/Unmerged and must not receive Batch 4 source changes.

## 1. Roadmap basis

The current `docs/ROADMAP.md` defines R2 as:
- Reusable chart/table/time-range controls.
- Instrument search/catalog and provider capability display.
- Watchlists and local alerts.
- Dashboard layout and reusable tiles.
- Market overview, FX rates and market pulse as data coverage permits.

R2 depends on stable R1 query/read models. The roadmap still labels R1 as in progress, so its exit criteria must be explicitly reconciled before R2 implementation begins.

## 2. Source audit — existing foundations

Verified at the Batch 3 branch head:

- `MainWindow` already has Market Explorer, Economic Data Explorer and Macro Calendar entry points.
- `ExplorerFilterPanel` is a reusable Qt component for dynamic filters and sorting, with independent state per explorer.
- Application query boundaries exist for market/economic data and catalog queries; UI does not directly own SQLite/provider clients.
- Market and Economic SQLite stores expose bounded, deterministic reads and local persisted-data catalogs.
- Catalog selectors already load stored instruments/datasets and support pagination; the application and SQLite query APIs accept search text, but MainWindow currently passes an empty search string.
- A `RefreshTaskController` application interface exists. `AppCompositionRoot` implements market/economic refresh start and cancellation.
- UI has independent refresh actions, cancellation, task status and indeterminate progress presentation.
- A custom `OqtChartWidget` renders market candles and economic observations and is populated from explorer query results.
- MainWindow tests cover explorer tabs, chart-widget presence, catalog selection/pagination, refresh start/cancel/completion/failure and independent module availability.

## 3. Confirmed gaps / limitations

- `OqtChartWidget` is private to `MainWindow.cpp`; it is not yet a reusable chart component/API for dashboard tiles or future research views.
- Existing chart tests verify widget presence, but the acceptance suite should add stronger data-to-render-model tests, empty/invalid series behavior and axis/time-range edge cases.
- MainWindow has no user-facing search controls for either persisted catalog, despite search support in the application and SQLite layers.
- Persisted catalog read models already contain source URL/attribution, retrieval time, quality, partial/truncated flags and latest/earliest period metadata, but the selector labels expose only a small subset.
- Application provider descriptor catalogs already exist for Yahoo Finance, BLS and FRED and are exposed from AppCompositionRoot; their capability/availability/authentication metadata is not displayed in the UI.
- FRED is registered as requiring API configuration; BLS and Yahoo Finance are declared enabled. FRED and BLS both declare dataset discovery unsupported. These are static declarations, not remote discovery or exhaustive coverage.
- SQL LIKE wildcard behavior for `%` and `_` is not specified/tested and must be made explicit before 4B implementation.
- The UI does not yet expose a clear provider capability/coverage view for each instrument or dataset.
- No watchlist domain model or local watchlist persistence workflow was found in the audited application/UI boundaries.
- No local alert rule/evaluation/notification workflow was found.
- No dashboard layout, saved tile configuration or reusable tile composition workflow was found.
- No dedicated market overview, FX rates or market-pulse workflow was found in the current shell.
- `docs/BUILDING.md` is stale: it describes the explorer as read-only and says refresh controls, charts and catalog discovery are future R1 work, despite their current implementation. R1 roadmap status/documentation needs reconciliation.

## 4. Proposed Batch 4 structure

Keep the work as cohesive vertical slices; do not implement all R2 features in one oversized change.

### 4A — Shared research components and R1 reconciliation
- Reconcile R1 exit criteria against the current implementation and CI evidence.
- Correct stale build/development documentation.
- Extract a reusable chart presentation contract/component from the MainWindow-private widget.
- Define shared table and time-range behavior without duplicating Market/Economic query logic.
- Add data-to-chart-model tests, range-boundary tests and UI regression coverage.

### 4B — Instrument search and provider capability discovery
- Add user-facing search to the existing persisted instrument/dataset catalogs.
- Display provider, supported intervals/frequencies, source attribution, freshness and quality/capability metadata where the source contract supports it.
- Keep remote provider discovery separate; do not claim a remote catalog where only local persisted data exists.
- Add deterministic query, paging, search and capability tests.

### 4C — Watchlists and local alerts
- Define canonical watchlist membership and local alert rule models.
- Use the existing Market database and application boundaries unless the audit demonstrates a justified migration.
- Define alert evaluation deterministically against persisted data; no background polling or external notification service by default.
- Add forward-only migration tests only if persistence changes are required.

### 4D — Dashboard layout and market overview
- Compose reusable tiles from stable application read models.
- Persist local dashboard layout with bounded, versioned configuration.
- Add market overview/FX/pulse only when supported by verified provider coverage and explicit source/freshness metadata.
- Do not fabricate missing market data or imply complete global coverage.

4A is accepted. 4B is source-audited in [BATCH_4B_CATALOG_DISCOVERY_AUDIT.md](BATCH_4B_CATALOG_DISCOVERY_AUDIT.md) and awaits maintainer acceptance before implementation. 4C–4D remain roadmap proposals.

## 5. Batch 4 constraints

- Preserve the modular monolith and existing separate Market/Economic SQLite databases.
- No microservices, cloud/server database, AI agent orchestration, live trading, broker credentials or custody features.
- No new market provider until official terms, attribution, rate limits, authentication and redistribution rights are reviewed.
- No hidden background polling; alerts must be deterministic and user-visible.
- No new dependency unless the source audit proves it necessary.
- Keep Batch 4 on its own branch/PR; do not add its implementation files to Batch 3 PR #25.
- Exact-head Push and PR CI must pass Configure, Build and Run tests for every accepted sub-batch.
- X230 integrated performance profiling remains deferred until the release-candidate stage after Batch 6.

## 6. Acceptance gates before implementation

- [ ] Maintainer confirms Batch 4 is mapped to roadmap R2.
- [ ] R1 exit criteria are reconciled and recorded as accepted or the remaining R1 gaps are isolated.
- [ ] Batch 4A scope and non-goals are approved before coding.
- [ ] Source audit lists exact files/classes to reuse and avoid duplicating.
- [ ] Unit, application, SQLite integration and Qt/UI test matrix is agreed.
- [ ] Branch and PR boundaries remain separate from Batch 3 PR #25.

## 7. Current next action

The next implementation candidate is Batch 4A, but it is not started. First obtain maintainer approval of the R2 mapping and Batch 4A boundary.