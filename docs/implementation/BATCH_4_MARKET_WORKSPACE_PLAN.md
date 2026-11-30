# Batch 4 — Shared Research UI & Market Workspace

- Date: 2026-11-29
- Status: Batch 4A–4D accepted; Batch 4E implementation verified by exact-head CI and awaiting explicit maintainer acceptance.
- Roadmap mapping: R2 — Shared research UI and market workspace.
- Planning/audit branch: `planning/batch-4-market-workspace`.
- Accepted Batch 4A baseline: `bca4ca1334ba287972dd3322a21b9c8bd7aef127`.
- Accepted Batch 4B branch: `feature/batch-4b-catalog-discovery` (PR #27 remains Draft/Open/Unmerged).
- Active Batch 4C branch: `feature/batch-4c-watchlists-alerts`, stacked on accepted Batch 4B HEAD `ccf3c3f7b7f3954ea67ca5ab62bcbfca8cb79990`.
- Batch 3 PR #25 remains Draft/Open/Unmerged and must not receive Batch 4 source changes.

## 1. Roadmap basis

The current `docs/ROADMAP.md` defines R2 as:
- Reusable chart/table/time-range controls.
- Instrument search/catalog and provider capability display.
- Watchlists and local alerts.
- Dashboard layout and reusable tiles.
- Market overview, FX rates and market pulse as data coverage permits.

R1 exit criteria were reconciled, documented and accepted in Batch 4A. Batch 4B now extends those stable read models with local catalog search and provider capability presentation; later R2 slices remain deferred.

## 2. Source audit — existing foundations

Verified at the accepted Batch 4A source baseline:

- `MainWindow` already has Market Explorer, Economic Data Explorer and Macro Calendar entry points.
- `ExplorerFilterPanel` is a reusable Qt component for dynamic filters and sorting, with independent state per explorer.
- Application query boundaries exist for market/economic data and catalog queries; UI does not directly own SQLite/provider clients.
- Market and Economic SQLite stores expose bounded, deterministic reads and local persisted-data catalogs.
- Catalog selectors already load stored instruments/datasets with bounded pagination. Batch 4B wires independent Market/Economic search fields to the existing application and SQLite query paths.
- A `RefreshTaskController` application interface exists. `AppCompositionRoot` implements market/economic refresh start and cancellation.
- UI has independent refresh actions, cancellation, task status and indeterminate progress presentation.
- Batch 4A extracts `oqt::app::ResearchChartWidget` as a reusable presentation component with dedicated data-state tests.
- MainWindow tests cover explorer tabs, chart-widget presence, catalog selection/pagination, refresh start/cancel/completion/failure and independent module availability.

## 3. Confirmed gaps / limitations

- Axis scaling, user-configurable time ranges and reusable table widgets remain explicit future R2 work.
- Batch 4B implementation now provides independent local catalog search, metadata/freshness/quality details, and read-only provider capability details from static application descriptors.
- Search semantics are trimmed, ASCII case-insensitive literal substring matching; `%`, `_` and backslash are escaped, with bound SQL parameters and stable bounded pagination.
- Provider descriptors are not remote negotiation or exhaustive coverage. Unknown provider IDs remain explicitly unknown; FRED configuration requirements and dataset-discovery flags are shown as declared.
- No watchlist domain model or local watchlist persistence workflow was found in the audited application/UI boundaries.
- No local alert rule/evaluation/notification workflow was found.
- No dashboard layout, saved tile configuration or reusable tile composition workflow was found.
- No dedicated market overview, FX rates or market-pulse workflow was found in the current shell.
- Watchlists, local alerts, dashboard composition and dedicated market overview/FX/pulse workflows remain future 4C/4D work and are not part of 4B.

## 4. Proposed Batch 4 structure

Keep the work as cohesive vertical slices; do not implement all R2 features in one oversized change.

### 4A — Shared research chart and R1 reconciliation (ACCEPTED)
- [x] Reconcile R1 exit criteria and correct stale build/development documentation.
- [x] Extract reusable `oqt::app::ResearchChartWidget` from MainWindow.
- [x] Add deterministic chart state tests and CMake integration.
- [x] Exact-head Push and PR CI passed Configure, Build and 34/34 tests on 2026-11-29.
- [x] Acceptance recorded in PR #26; PR remains Draft/Open/Unmerged.

### 4B — Instrument search and provider capability discovery (ACCEPTED)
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

4A and 4B are accepted. 4C source audit is underway on `feature/batch-4c-watchlists-alerts`, stacked on accepted Batch 4B. 4D remains deferred.

## 5. Batch 4 constraints

- Preserve the modular monolith and existing separate Market/Economic SQLite databases.
- No microservices, cloud/server database, AI agent orchestration, live trading, broker credentials or custody features.
- No new market provider until official terms, attribution, rate limits, authentication and redistribution rights are reviewed.
- No hidden background polling; alerts must be deterministic and user-visible.
- No new dependency unless the source audit proves it necessary.
- Keep Batch 4 on its own branch/PR; do not add its implementation files to Batch 3 PR #25.
- Exact-head Push and PR CI must pass Configure, Build and Run tests for every accepted sub-batch.
- X230 integrated performance profiling remains deferred until the release-candidate stage after Batch 6.

## 6. Acceptance gates and status

- [x] Batch 4 mapped to roadmap R2.
- [x] R1 exit criteria reconciled and accepted through Batch 4A.
- [x] Batch 4A accepted with exact-head CI and 34/34 tests.
- [x] Batch 4B source audit and implementation boundary approved by maintainer.
- [x] Dedicated 4B branch/PR stacked on Batch 4A; PR #25 remains isolated.
- [x] Batch 4B exact-head PR CI passed Configure, Build and Run tests: 34/34 (2026-11-30).\n- [x] Batch 4B explicitly accepted by maintainer on 2026-11-30; PR #27 remains Draft/Open/Unmerged.

## 7. Historical next action (superseded)

The original next action after Batch 4B was to audit and implement Batch 4C. That work was completed and accepted, followed by accepted Batch 4D. Current status and next action are recorded in Section 18.

## 8. Batch 4B implementation verification (2026-11-30)

- Active implementation branch: `feature/batch-4b-catalog-discovery`.
- Verified source/docs HEAD before this verification record: `05bbd55c8e1e2d82309c0052af275e1abf055ba5`.
- Push workflow #46292878412: SUCCESS — Configure, Build, Run tests; 34/34 passed.
- PR workflow #46292883104: SUCCESS — Configure, Build, Run tests; 34/34 passed. The PR workflow checked out the merge of the verified head into accepted Batch 4A `bca4ca1334ba287972dd3322a21b9c8bd7aef127`.
- Search UI, catalog metadata and descriptor-based provider details are implemented within the approved 4B boundary. SQL search remains parameterized, escaped literal substring matching, and bounded/deterministic.
- Status: implementation and CI verification complete; awaiting explicit maintainer acceptance. PR #27 remains Draft/Open/Unmerged. Do not start 4C before acceptance.
- X230 integrated verification remains deferred until after Batch 6 / release-candidate stage.


## 9. Corrected Batch 4B exact-head verification (2026-11-30)

- Backslash literal-search regression coverage was added for both Market and Economic catalogs.
- Initial PR run #46296625294 exposed an invalid Economic test fixture (observation identifiers did not match the modified dataset identifiers); this was a test-data issue, not a production-code failure.
- Fixture corrected in commit `f77d099d63328f2516b2bcf9c6e3efad70c24654`.
- PR workflow #46299763395 checked out merge commit `1c3057f` containing that fix on accepted Batch 4A baseline `bca4ca1334ba287972dd3322a21b9c8bd7aef127`.
- Configure, Build and Run tests all succeeded; CTest: 34/34 passed, 0 failed.
- This supersedes the earlier 4B verification reference to head `05bbd55c8e1e2d82309c0052af275e1abf055ba5` for final test evidence.
- Status: awaiting explicit maintainer acceptance. PR #27 remains Draft/Open/Unmerged; do not merge or start 4C before acceptance.


## 12. Batch 4B acceptance and Batch 4C authorization (2026-11-30)

- Maintainer explicitly accepted Batch 4B.
- Latest documentation HEAD `ccf3c3f7b7f3954ea67ca5ab62bcbfca8cb79990` passed PR workflow #46340186205: Configure SUCCESS, Build SUCCESS, Run tests SUCCESS; CTest 34/34 passed, 0 failed (11.03 seconds).
- PR #27 remains Draft/Open/Unmerged; no merge was performed.
- New Batch 4C branch `feature/batch-4c-watchlists-alerts` was created from the accepted 4B HEAD above.
- Batch 4C begins with source audit/design only: canonical watchlist membership, local alert rules, deterministic evaluation from persisted Market data, and visible local alert history. No background polling or external notifications by default.
- Batch 4D remains deferred. X230 integrated profiling remains deferred until after Batch 6 / release-candidate stage.


## 13. Batch 4C source audit prepared (2026-11-30)

- Added `docs/implementation/BATCH_4C_WATCHLISTS_LOCAL_ALERTS_AUDIT.md` on `feature/batch-4c-watchlists-alerts` (commit `bb0f106c49f4de0ead2de752d904848a8c59a1c0`).
- Audit verifies the Market SQLite store is at schema version 2, canonical market series/bars are keyed by provider/instrument/interval and timestamp, and AppCompositionRoot owns the Market store behind application boundaries.
- Proposed 4C: canonical-instrument watchlists; local threshold-crossing rules scoped to provider/instrument/interval; deterministic on-demand evaluation against persisted closes; idempotent local event history; reuse Market DB with forward-only v3 migration if tables are added.
- No polling, automatic refresh, network calls during evaluation, external notifications, broker/live-trading actions, Economic DB changes or Batch 4D scope.
- Implementation has not started. Awaiting maintainer review/approval of the audit boundary.


## 14. Batch 4C implementation progress (2026-11-30)

- Added validated domain models for watchlists, canonical instrument membership, local alert rules and alert events; deterministic cross-above/cross-below evaluation uses ordered candle timestamps and strict threshold-cross semantics.
- Added Market SQLite schema v3 migration with local watchlists, membership, alert rules and idempotent event tables. Foreign keys cascade membership/rules/events safely; indexes and checks constrain local data. Migration is forward-only and preserves existing instrument/series tables.
- Added `SqliteWatchlistStore` for local CRUD and idempotent event persistence, plus `WatchlistWorkspace` application use cases. Explicit evaluation pages persisted bars in bounded batches, oldest-to-newest, and does not invoke providers or refresh.
- Added a Watchlists & Alerts UI panel with CRUD, rule enable/disable/delete, explicit saved-data evaluation and local history; it is added to the shell only when the Market module initializes the workspace.
- Added tests for domain validation/crossings, SQLite CRUD/event idempotency, v2-to-v3 preservation, composition-root availability and explicit persisted-data evaluation.
- Current status: implementation is committed on `feature/batch-4c-watchlists-alerts`; build/test CI verification pending. No PR merge performed.


## 15. Batch 4C acceptance and Batch 4D audit handoff (2026-11-30)

- Batch 4C accepted by maintainer after exact-head Push run #46359342988 and PR run #46359349759 passed on `c75ff1244fa828834964ab5778de92a106dc77c8`; Linux / Qt 6.8.3 Configure/Build succeeded and CTest passed 37/37, 0 failed.
- PR #28 remains Draft/Open/Unmerged. No merge was performed or authorized.
- Batch 4D source audit is prepared in `docs/implementation/BATCH_4D_DASHBOARD_MARKET_OVERVIEW_AUDIT.md` on `feature/batch-4d-dashboard-market-overview`; PR #29 is Draft/Open and targets accepted Batch 4C branch.
- Audit scope: bounded/versioned local dashboard layout, allowlisted reusable tiles, and a Market Overview derived only from persisted Market read models with explicit provenance, freshness, partial, empty and unavailable states.
- Existing `MainWindow` owns page-specific UI state; `ResearchChartWidget` is reusable but is not a generic tile host. Application Market/Economic read models and `WatchlistWorkspace` are available safe inputs. No existing dashboard layout model/repository was identified in inspected sources.
- No Batch 4D implementation has started. Await explicit maintainer approval of the audit before coding. FX/live quotes, new providers, polling, AI, external notifications and trading remain excluded.


## 16. Batch 4D implementation progress (2026-11-30)

- Maintainer approved the Fincept-inspired UI direction. The public Fincept architecture and dashboard patterns are design references only; no Fincept code, assets, logos, fonts or Enterprise-only materials are reused. Public Fincept repo is AGPL-3.0; future source reuse requires separate license review.
- Added original `DashboardPanel` and registered it as the first workspace tab.
- Initial tiles: Market Catalog, Market Chart, Watchlists and Local Alerts. Data comes through existing `MarketInstrumentCatalogQuery`, `MarketExplorerQuery`, `WatchlistWorkspace` and `ResearchChartWidget`.
- Dark terminal styling, manual refresh, explicit local SQLite / no-network status, tile visibility and ordering persisted through QSettings.
- Current layout uses a two-column grid. Drag/resize/docking, named templates, ticker bar and command palette are not implemented in this initial slice and require a separate incremental plan/test.
- Added `tst_dashboard_panel` for tile creation, honest source status, visibility restore and persisted tile ordering.
- Current branch head after these changes: `c8038b821aa7ae25fa4a8c5d431ad41dbfd82598`. Exact-head CI is running; do not claim build/test success until confirmed.


## 17. Batch 4E — Native Qt dock workspace implementation and verification (2026-11-30)

- Source audit: `docs/implementation/BATCH_4E_TERMINAL_WORKSPACE_AUDIT.md`; audit PR #30. Maintainer explicitly approved native Qt docking on 2026-11-30.
- Implementation branch: `feature/batch-4e-native-dock-workspace`; PR #31 targets accepted Batch 4D branch and remains Draft/Open/Unmerged.
- Replaced the fixed two-column dashboard grid with a nested native Qt `QMainWindow` dock host. The four existing panels are `QDockWidget` instances: Market Catalog, Market Chart, Watchlists and Local Alerts.
- Panels support moving, floating, closing, resizing, docking in supported areas and tabification. No third-party docking dependency.
- Persisted dock state and geometry in versioned local QSettings keys `dashboard/dockState/v1` and `dashboard/dockGeometry/v1`; retained `dashboard/visibleTiles` and `dashboard/tileOrder`; added Reset Layout.
- Existing application query boundaries and local/read-only semantics are unchanged. Explorer, Economic Explorer, Macro Calendar and Watchlists tabs are unchanged. No schema migration, network polling, live quotes, external notifications or trading behavior.
- A visibility restore regression was found during CI: Qt `restoreState()` could override `dashboard/visibleTiles`. Commit `9331a9adaca64740e47b77ff7afb813a11a71547` reapplies saved visibility after dock-state restoration and repairs invalid state.
- Dashboard tests cover dock capabilities, floating-state persistence, hidden-panel restoration and reset behavior.
- Exact code HEAD `9331a9adaca64740e47b77ff7afb813a11a71547`: Push workflow #46366070560 SUCCESS; PR workflow #46366076883 SUCCESS; Linux / Qt 6.8.3 Configure and Build succeeded; CTest 38/38 passed, 0 failed.
- Fincept is used only as a high-level UX reference; no source, assets, fonts, branding or Enterprise-only materials were copied.
- Status: implementation and exact-head CI verification complete; awaiting explicit maintainer acceptance. PR #31 remains Draft/Open/Unmerged; no merge was performed.

## 18. Current status and next action

- Accepted: Batch 4A, 4B, 4C and 4D.
- Batch 4E implementation has passed exact-head Push and PR CI on commit `9331a9adaca64740e47b77ff7afb813a11a71547`, with CTest 38/38.
- Documentation is being synchronized on the Batch 4E implementation branch. Documentation-only commits will trigger CI again and must be verified at their exact resulting HEAD.
- Next action after documentation verification: present Batch 4E for explicit maintainer acceptance. Do not merge PR #31 without separate explicit authorization.
- X230 integrated performance profiling remains deferred until the release-candidate stage after Batch 6.


## 19. Batch 4F — Market Overview & Pulse source audit (2026-11-30)

- Batch 4E was explicitly accepted by the maintainer. PR #31 remains Draft/Open/Unmerged.
- Batch 4F audit: `docs/implementation/BATCH_4F_MARKET_OVERVIEW_PULSE_AUDIT.md`, PR [#32](https://github.com/kaajis-kuy/open-quant-terminal/pull/32), branch `planning/batch-4f-market-overview-audit`.
- Baseline is accepted Batch 4E documentation HEAD `3b18d98fa4e3b4b560795e95ed9ff98307f70b66`.
- Findings: current local Market catalog and OHLCV query foundations are sufficient for a bounded overview, but the application has no cross-instrument overview read model. Existing LOCAL TAPE is a small dashboard ticker, not a full overview workflow.
- Proposed scope: local persisted-data Market Overview & Pulse, selected bounded instrument set, deterministic read model, candle and retrieval timestamps, source/provider/interval, currency, quality and stale/empty/partial/unavailable states. No live quote or complete-market claims.
- FX is deferred: current Yahoo provider descriptor only declares historical OHLCV for equity/ETF/index. No FX operation or asset class is declared; a separate provider/source terms audit is required.
- No code, schema, provider, network polling, streaming, trading or third-party dependency has been added. Audit only; await explicit maintainer approval before implementation.
- PR #32 remains Draft/Open/Unmerged; no merge.


## 20. Batch 4F implementation — Local Market Overview & Pulse (2026-11-30)

- Audit PR #32 passed both Push and PR CI; maintainer approved the audit and implementation scope.
- Implementation PR: [#33](https://github.com/kaajis-kuy/open-quant-terminal/pull/33), branch `feature/batch-4f-market-overview-pulse`.
- Application boundary: new `MarketOverviewQuery` takes persisted catalog entries and uses an injected series loader. The composition root reads at most two latest stored candles per selected series; Dashboard UI does not receive SQLite stores or provider clients.
- Read model: deterministic ordering; max 50 results; latest/previous close; percentage change only for finite close values and non-zero previous close; explicit unavailable reason; provider/instrument/interval/currency; candle and retrieval timestamps; quality and empty/partial/failed/unavailable states.
- UI: fifth native Qt dock panel, max 20 of first 50 catalog entries, persisted-data-only / NOT LIVE labeling. Existing panels and other tabs remain unchanged.
- Settings: legacy four-panel visibility/order settings migrate to layout version 2 and include the new dock without discarding existing preferences.
- Tests added: `tst_market_overview_query` and expanded `tst_dashboard_panel`.
- Exclusions retained: FX, provider changes, live quotes, polling/streaming, schema migration, trading/wallet operations, third-party dependencies.
- Initial code HEAD `13c31038e53ae3b53bf1e6f98825e03f5f8dd690`; compile namespace correction HEAD `fafb7d1ed009dee347031c18bd0e172ba92395d3`; test isolation fix and verified code HEAD `5fc10e4095dd4822aea8d10aeade27bfa18a4122`.
- CI verification on exact code HEAD: Push run [#46377047119](https://github.com/kaajis-kuy/open-quant-terminal/actions/runs/46377047119) SUCCESS and PR run [#46377054078](https://github.com/kaajis-kuy/open-quant-terminal/actions/runs/46377054078) SUCCESS; Linux / Qt 6.8.3 Configure + Build succeeded; CTest 39/39 passed, 0 failed in both.
- Test correction: `hiddenTilesAreRestoredFromSettings()` now clears QSettings before configuring its legacy visibility scenario, isolating it from settings written by earlier test cases.
- Status: implementation verification passed; final documentation synchronization and exact documentation-HEAD CI remain required before requesting maintainer acceptance. PR #33 remains Draft/Open/Unmerged.


## 21. Batch 4F acceptance and Batch 4G audit — 2026-11-30

- Maintainer explicitly accepted Batch 4F — Market Overview & Pulse on 2026-11-30.
- Final documentation-head Push workflow #46378511558 and PR workflow #46378515346 both SUCCESS; Configure/Build passed and CTest was 39/39 with 0 failures in both workflows.
- Implementation PR #33 remains Draft/Open/Unmerged. No merge was performed.
- Batch 4G source audit is recorded in `docs/implementation/BATCH_4G_RESEARCH_CHART_CONTROLS_AUDIT.md`, audit PR #34, branch `planning/batch-4g-chart-controls-audit`, based on accepted Batch 4F documentation HEAD `99e35cfd51bcedaf0cfe9928c3eecc560c82bc79`.
- Findings: `ResearchChartWidget` is reusable and already supports Market candles/volume and Economic lines, but current charts display only the active 200-row table page. No time-range presets/custom range, readable x-axis labels, or viewport/zoom/pan/reset API exists. Auto-fit Y-axis is implicit and has a fixed padding fallback for constant values.
- Existing `ExplorerQuerySpecification` supports parameterized Market Timestamp and Economic Period comparisons; SQL reads are stable and bounded to a maximum page size of 5,000. This supports a small incremental solution without a new storage schema or provider.
- Proposed scope: shared validated range contract; practical presets and optional custom range; chart read independent of table pagination but bounded and explicitly marked when truncated; readable date/time ticks; robust auto-fit Y axis; retain Qt painter and avoid new dependency.
- Advanced drawing tools, technical indicators, linked cursors, logarithmic scale, streaming/live quotes, new providers, schema changes, trading and wallet actions are deferred.
- Audit only: no implementation changes. Batch 4G implementation requires explicit maintainer approval after review. PR #34 remains Draft/Open/Unmerged.
