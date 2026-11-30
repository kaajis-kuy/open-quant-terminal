# Batch 4E — Terminal Workspace Refinement: Source Audit

- Audit date: 2026-11-30
- Base: accepted Batch 4D implementation and documentation, commit `9aac4381fc182da30b94faa56e9a463a571c15eb`.
- Audit branch: `planning/batch-4e-terminal-workspace-audit`.
- Roadmap mapping: R2 — reusable dashboard tiles and configurable workspace.
- Status: approved and implemented on `feature/batch-4e-native-dock-workspace`; exact-head Push and PR CI passed.
- Dependency: Batch 4D explicitly accepted after exact-head CI passed (38/38).

## 1. Objective

Move OQT from a fixed dashboard grid toward a practical multi-panel research workstation inspired by the interaction patterns of Fincept Terminal. The next increment should improve workspace composition without destabilizing the existing Market, Economic, Macro Calendar, Watchlist and Dashboard workflows.

The audit prioritizes native Qt capabilities and reuse over introducing a third-party docking framework. It does not authorize a wholesale rewrite of MainWindow or a generic plugin system.

## 2. Verified current implementation

### 2.1 Main application shell

- `src/app/MainWindow.h/.cpp` implements the application shell as a `QMainWindow` containing a central `QTabWidget` named `workspaceTabs`.
- MainWindow owns page-specific widget pointers, query specifications, paging offsets, refresh state and event handlers for Market Explorer, Economic Explorer and Macro Calendar.
- `src/main.cpp` wires the Dashboard and Watchlists & Alerts pages into the existing tab widget using the composition root.
- The current shell has no audited workspace abstraction for reusable panels, saved workspace profiles, command routing or keyboard-first navigation.
- The tabbed shell is stable and covered by `tests/tst_main_window.cpp`; preserve its current behavior as the compatibility baseline.

### 2.2 Dashboard layout

- `src/app/DashboardPanel.h/.cpp` owns four tile frames: Market Catalog, Market Chart, Watchlists and Local Alerts.
- Tiles are arranged in a fixed two-column `QGridLayout`.
- The PANELS menu supports show/hide and move earlier/later. Ordering and visibility are stored in `QSettings` keys `dashboard/tileOrder` and `dashboard/visibleTiles`.
- The order list is normalized against a fixed allowlist of four tile IDs; unknown IDs are ignored and missing IDs are appended.
- There is no drag-and-drop reorder, user-controlled resizing, floating/docking, named layout profile, import/export or reset-to-default workflow.
- Each tile is currently constructed internally as a `QFrame`; there is no independently reusable tile-widget interface or stable registry/factory.
- `ResearchChartWidget` is reusable as a chart presentation component, but dashboard tile composition is not yet generalized.

### 2.3 Existing platform support and constraints

- OQT already uses Qt Widgets and `QMainWindow`, so native `QDockWidget`, dock areas, tabified docks and `QMainWindow::saveState/restoreState` are available design options without assuming a new dependency.
- Persisted state must use stable object names and a versioned settings key; restore must be defensive against removed/unknown panels and malformed state.
- Existing application boundaries are appropriate: workspace widgets must continue to consume application use cases/read models and must not receive SQLite stores or provider clients.
- Batch 4D's local-only behavior, independent Market/Economic availability and read-only default remain invariants.

## 3. Design alternatives assessed

### Option A — Improve the existing grid

Add drag-reorder, splitter-based resize and named layouts inside `DashboardPanel`.

- Lower migration risk and preserves the tab shell.
- Still limited to a dashboard canvas; does not provide a true multi-panel terminal workspace.
- More custom geometry and persistence logic would need to be maintained.

### Option B — Native Qt dock workspace (recommended for audit approval)

Extract the dashboard tiles into reusable panel widgets and host them in a dedicated `QMainWindow`-based workspace using native `QDockWidget`.

- Enables move, resize, float, tabify and dock-area arrangements using Qt Widgets.
- Can persist/restores geometry and dock state with Qt's native save/restore APIs, supplemented by a versioned OQT layout profile.
- Avoids a third-party docking dependency and fits the existing C++/Qt architecture.
- Requires careful testing for stable object names, missing panels, corrupted settings, first-run defaults, reset and restore across app versions.
- Keep existing Explorer and Macro Calendar tabs intact in the first slice; do not convert every application page to dock widgets at once.

### Option C — Third-party docking framework

Not recommended at this stage. It adds build, licensing, packaging and compatibility risk before native Qt capability has been proven insufficient. Any dependency requires a separate technical and license audit.

## 4. Proposed bounded Batch 4E scope

1. Extract the four existing dashboard tile contents into reusable, independently testable panel widgets while preserving their current application query dependencies.
2. Introduce a dedicated dashboard workspace host that uses native Qt docking primitives for those panels.
3. Provide deterministic first-run default layout, dock/undock, resize, tabify and move between supported dock areas.
4. Persist one local default workspace layout using versioned QSettings state; add a visible Reset Layout action.
5. Validate restore behavior when a panel is unavailable, a saved panel is unknown, settings are corrupt or a future layout version is unsupported.
6. Preserve the existing Dashboard entry point and all current data/status semantics, including LOCAL TAPE being persisted-data-only.
7. Add widget-level and integration tests for panel presence, dock operations, save/restore, reset and degraded/missing-panel recovery.

Named multiple profiles, layout import/export, command palette, global keyboard shortcut framework, plugin discovery and converting all application tabs to docks are deferred. They should not be bundled into this vertical slice.

## 5. Architecture and safety boundaries

- UI composition: Dashboard workspace host → reusable panel widgets → application query/use-case interfaces.
- No direct SQLite/provider-client access from panel widgets.
- No background refresh, network polling, live quote claims, external notifications or live trading.
- Keep Market and Economic modules independently available.
- Keep layout metadata in local settings; do not add a Market/Economic database migration.
- Use native Qt docking unless the audit implementation proves a concrete blocker.
- No copied Fincept source/assets/branding. Fincept remains a high-level UX reference only; any source reuse requires separate AGPL-3.0 review.

## 6. Required tests

### Panel composition
- All four panel types instantiate with stable object names and retain their current data boundaries.
- Panel can be hidden, shown, docked, floated, resized and tabified.
- Missing Market or Watchlists dependency is represented honestly without preventing other panels from opening.

### Persistence and recovery
- First-run default layout is deterministic.
- Dock state and geometry save/restore across a new workspace instance.
- Reset returns to the documented default layout.
- Unknown panel IDs, corrupt state and unsupported layout version degrade safely.
- A missing optional panel does not make the workspace unopenable.
- Settings migration does not overwrite unrelated QSettings keys.

### Regression
- Existing Dashboard source status, LOCAL TAPE, tile data, manual refresh and read-only semantics remain unchanged.
- Market Explorer, Economic Explorer, Macro Calendar and Watchlists workflows continue to pass existing tests.
- No UI path receives direct storage/provider dependencies.

## 7. Acceptance gates

1. Maintainer explicitly approves this audit and the native Qt docking direction before implementation.
2. Implementation stays on a dedicated Batch 4E feature branch based on accepted Batch 4D.
3. Add deterministic UI and settings persistence/recovery tests.
4. Exact-head Push and PR CI must pass Configure, Build and CTest.
5. Review final diff for dependency/licensing, persistence and architectural scope creep.
6. Update the Batch 4 plan and all five Notion pages at implementation, test and acceptance milestones.
7. Keep the PR Draft/Open/Unmerged unless the maintainer separately authorizes otherwise.

## 8. Current status and recommendation

Batch 4D is accepted; its implementation HEAD `1f3f844eff178d1320222d8f92851eb5d02ffe80` passed both Push workflow #46361028841 and PR workflow #46361034531, with CTest 38/38 passed and 0 failed. Its documentation sync commit is `9aac4381fc182da30b94faa56e9a463a571c15eb`; PR #29 remains Draft/Open/Unmerged.

Recommendation: approve a narrow native-Qt dock workspace for the four existing dashboard panels. This recommendation was explicitly approved by the maintainer on 2026-11-30; implementation and exact-head CI verification are complete.

## 9. Implementation outcome and verification (2026-11-30)

- Implementation branch: `feature/batch-4e-native-dock-workspace`; PR #31 targets accepted Batch 4D and remains Draft/Open/Unmerged.
- Replaced the fixed two-column dashboard grid with a nested native Qt `QMainWindow` dock host containing the four existing panels as `QDockWidget` instances: Market Catalog, Market Chart, Watchlists and Local Alerts.
- Enabled movable, floatable, closable docks, dock-area placement, resizing and tabification; no third-party docking dependency was introduced.
- Persisted native dock state and geometry using versioned QSettings keys `dashboard/dockState/v1` and `dashboard/dockGeometry/v1`; retained the existing visibility/order preferences and added Reset Layout.
- Regression testing exposed a restore-order defect: Qt `restoreState()` could override the explicit visibility preference. Commit `9331a9adaca64740e47b77ff7afb813a11a71547` reapplies the saved visibility preference after successful dock-state restoration and repairs invalid saved state.
- Dashboard panel tests cover native dock capabilities, floating-state persistence, visibility restoration and Reset Layout.
- Exact implementation HEAD `9331a9adaca64740e47b77ff7afb813a11a71547`: Push workflow #46366070560 SUCCESS and PR workflow #46366076883 SUCCESS; Linux / Qt 6.8.3 Configure and Build succeeded; CTest 38/38 passed, 0 failed.
- Scope remains bounded: no database/schema changes, network polling, live quote claims, external notifications, trading actions or changes to Explorer/Economic/Macro Calendar/Watchlists tabs.
- Fincept remains a high-level UX reference only; no Fincept code, assets, fonts, logos, branding or Enterprise-only materials were reused.
- Batch 4E implementation is verified and awaiting explicit maintainer acceptance. Do not merge PR #31 without separate authorization.