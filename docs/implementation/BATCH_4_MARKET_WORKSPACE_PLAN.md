# Batch 4 — Shared Research UI & Market Workspace

- Date: 2026-11-29
- Status: Batch 4A implementation in progress; R1 reconciliation complete; exact-head CI pending.
- Roadmap mapping: R2 — Shared research UI and market workspace.
- Planning/audit branch: `planning/batch-4-market-workspace`.
- Active implementation branch: `feature/batch-4a-shared-research-ui`.
- Base: Batch 3 accepted branch head `ac127f40eb5e6b6069123950369e51ff57f85377` (documentation/acceptance sync on top of the CI-verified Batch 3 code).
- Batch 3 PR #25 remains Draft/Open/Unmerged and must not receive Batch 4 source changes.

## 1. Roadmap basis

The current `docs/ROADMAP.md` defines R2 as:
- Reusable chart/table/time-range controls.
- Instrument search/catalog and provider capability display.
- Watchlists and local alerts.
- Dashboard layout and reusable tiles.
- Market overview, FX rates and market pulse as data coverage permits.

R2 depends on stable R1 query/read models. R1 exit criteria have now been reconciled against source, test coverage and prior exact-head CI. The roadmap and build guide are updated to mark R1 complete; Batch 4A still requires its own exact-head CI before acceptance.

## 2. Source audit — existing foundations

Verified at the Batch 3 branch head:

- `MainWindow` already has Market Explorer, Economic Data Explorer and Macro Calendar entry points.
- `ExplorerFilterPanel` is a reusable Qt component for dynamic filters and sorting, with independent state per explorer.
- Application query boundaries exist for market/economic data and catalog queries; UI does not directly own SQLite/provider clients.
- Market and Economic SQLite stores expose bounded, deterministic reads and local persisted-data catalogs.
- Catalog selectors already load stored instruments/datasets and support pagination.
- A `RefreshTaskController` application interface exists. `AppCompositionRoot` implements market/economic refresh start and cancellation.
- UI has independent refresh actions, cancellation, task status and indeterminate progress presentation.
- A custom `OqtChartWidget` previously lived privately in `MainWindow.cpp`; Batch 4A extracts it as `oqt::app::ResearchChartWidget`, a standalone presentation component that consumes canonical vectors only.
- MainWindow tests cover explorer tabs, chart-widget presence, catalog selection/pagination, refresh start/cancel/completion/failure and independent module availability.

## 3. Confirmed gaps / limitations

- The extracted chart component now has a small observable data-state contract (`hasData`, `dataPointCount`) and dedicated tests for market bars, valid/missing economic points, mode switching and clearing.
- Axis scaling, user-configurable time ranges and reusable table widgets are not part of this 4A extraction; keep them as explicit follow-up R2 work rather than adding speculative abstractions.
- Catalog query APIs accept search text, but the current MainWindow catalog selectors call them with an empty search string; a user-facing search workflow is not established.
- The UI does not yet expose a clear provider capability/coverage view for each instrument or dataset.
- No watchlist domain model or local watchlist persistence workflow was found in the audited application/UI boundaries.
- No local alert rule/evaluation/notification workflow was found.
- No dashboard layout, saved tile configuration or reusable tile composition workflow was found.
- No dedicated market overview, FX rates or market-pulse workflow was found in the current shell.
- `docs/BUILDING.md` is stale: it describes the explorer as read-only and says refresh controls, charts and catalog discovery are future R1 work, despite their current implementation. R1 roadmap status/documentation needs reconciliation.

## 4. Proposed Batch 4 structure

Keep the work as cohesive vertical slices; do not implement all R2 features in one oversized change.

### 4A — Shared research chart and R1 reconciliation (ACTIVE)
- [x] Audit R1 implementation against roadmap exit criteria, source boundaries and existing tests.
- [x] Correct stale `docs/BUILDING.md` and reconcile R1 status/implementation notes in `docs/ROADMAP.md`.
- [x] Extract `oqt::app::ResearchChartWidget` from `MainWindow.cpp`; it accepts canonical market bars/economic observations and has no provider, storage or network dependency.
- [x] Add chart data-state tests for empty/clear, market bars, missing/invalid economic points and mode switching.
- [ ] Run exact-head Push and PR CI (Configure, Build, Run tests) and inspect full results.
- [ ] Update all five Notion tracking pages with exact-head evidence and close 4A after CI passes.

Non-goals for 4A: table/time-range component extraction, catalog search, provider capability discovery, watchlists, alerts, dashboards and new market data sources. Existing `ExplorerFilterPanel` remains the shared typed filter/sort component; additional abstractions should wait for a concrete second consumer.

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

4A is approved and in implementation. 4B–4D remain roadmap proposals and will be source-audited before their respective implementation starts.

## 5. Batch 4 constraints

- Preserve the modular monolith and existing separate Market/Economic SQLite databases.
- No microservices, cloud/server database, AI agent orchestration, live trading, broker credentials or custody features.
- No new market provider until official terms, attribution, rate limits, authentication and redistribution rights are reviewed.
- No hidden background polling; alerts must be deterministic and user-visible.
- No new dependency unless the source audit proves it necessary.
- Keep Batch 4 on its own branch/PR; do not add its implementation files to Batch 3 PR #25.
- Exact-head Push and PR CI must pass Configure, Build and Run tests for every accepted sub-batch.
- X230 integrated performance profiling remains deferred until the release-candidate stage after Batch 6.

## 6. Batch 4A scope and acceptance

- [x] Maintainer confirmed continuation on the R2 → 4A → 4B sequence.
- [x] R1 exit criteria reconciled; roadmap marks R1 complete and R0 governance remains separate.
- [x] 4A scope/non-goals recorded before source implementation.
- [x] Source audit records existing chart, filter panel, query, catalog and refresh components to reuse.
- [x] Test matrix includes chart state tests plus the full existing Qt/UI, provider mock HTTP, query and SQLite regression suites.
- [x] Batch 4 implementation is isolated from Batch 3 PR #25.
- [ ] Exact-head Push and PR CI passed and verified.
- [ ] Five Notion pages updated with final 4A CI evidence.

## 7. Current next action

Complete exact-head CI for `feature/batch-4a-shared-research-ui`. If both Push and PR Configure/Build/Run tests pass, record Batch 4A accepted and proceed to a separate 4B source audit for user-facing catalog search and provider capability/coverage display.