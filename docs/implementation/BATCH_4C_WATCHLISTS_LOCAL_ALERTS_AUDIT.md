# Batch 4C — Watchlists & Local Alerts: Source Audit

- Audit date: 2026-11-30
- Source baseline: accepted Batch 4B documentation HEAD `ccf3c3f7b7f3954ea67ca5ab62bcbfca8cb79990`.
- Implementation branch: `feature/batch-4c-watchlists-alerts`.
- Status: initial source audit approved by maintainer on 2026-11-30; implementation in progress.
- Depends on: Batch 4A and Batch 4B accepted. Batch 4B PR #27 remains Draft/Open/Unmerged; no merge performed.

## 1. Objective

Add local, persisted watchlists and deterministic local price alerts to the existing Market workspace. Keep all state on the user's machine, use canonical instrument identities, and evaluate alerts only against data already persisted in the Market SQLite database. No live trading, broker credentials, remote notification service, or implicit background polling.

## 2. Verified foundations

### 2.1 Market data identity and persistence

- `src/core/data/MarketData.h` defines provider-neutral `CanonicalMarketSeries` with `providerId`, canonical `instrumentId`, `providerSymbol`, `interval`, currency, OHLCV bars, provenance and quality.
- `CanonicalMarketBar` provides timestamp and OHLCV values; its timestamp is the deterministic event-time key for local alert evaluation.
- `src/core/storage/SqliteMarketDataStore.h` is the existing Market SQLite persistence boundary. It already supports instrument/series persistence, bounded series reads, range reads, catalog queries, integrity checks and backups.
- `src/core/storage/SqliteMarketDataStore.cpp` owns Market schema initialization and currently declares schema version 2. Existing series and bars are keyed by provider/instrument/interval, and bars are keyed by timestamp. Foreign-key constraints and transactional migrations are already used.
- The Market database is distinct from the Economic database. 4C should not add watchlist or alert state to the Economic database.

### 2.2 Composition and application boundaries

- `src/app/AppCompositionRoot.h/.cpp` owns the Market store and its application services and wires application query objects to the store.
- Market and Economic modules initialize independently. A failure in one module should not be coupled to watchlist availability in the other.
- `MainWindow` receives application query/controller interfaces; it does not own SQLite connections or provider clients.
- Existing Market explorer query and catalog query objects establish the pattern for adding narrow watchlist and alert use-case interfaces.
- Existing market refresh persists data through the Market ingestion/store path. 4C can evaluate persisted bars without invoking a provider or starting a refresh.

### 2.3 Existing feature gaps

- The prior Batch 4 roadmap audit found no watchlist domain model, membership persistence workflow, local alert rule model, alert evaluation workflow, or local alert history.
- No existing alert polling scheduler or external notification integration was found in the audited application boundaries.
- No new provider capability is required for local watchlists or persisted-data evaluation.

## 3. Proposed domain and persistence boundary

### Watchlists
- A watchlist has a stable local ID, user-visible name and created/updated timestamps.
- Membership references the canonical `instrument_id`, not provider-specific symbols. A canonical instrument can therefore be represented once even if it has identifiers at multiple providers.
- Membership must be unique within a watchlist. Deleting a watchlist removes its membership rows; deleting an instrument should not silently orphan memberships (define FK behavior explicitly).
- Initial scope: create, rename, delete watchlists; add/remove canonical instruments; list watchlists and their members with deterministic ordering.

### Local alert rules
- A rule references a canonical instrument plus an explicit provider ID and interval, because persisted bars are scoped by provider/instrument/interval.
- Initial conditions should be deliberately small and deterministic: close crosses above a threshold or close crosses below a threshold.
- Rules have enabled/disabled state and local timestamps. Threshold must be finite and positive; provider, instrument and interval identifiers must be non-empty.
- Initial evaluation is explicit/on-demand against already persisted bars. It must not trigger a provider request, refresh, scheduler, or network call.
- Evaluation uses consecutive stored closes ordered by candle timestamp. A crossing is recorded only when the prior close is on the non-triggering side and the current close is on the triggering side. Document equality behavior and test it.
- Persist local alert events with rule ID, candle timestamp, observed close and evaluation/creation time. Enforce a unique key on (rule ID, candle timestamp) so repeated evaluation is idempotent.
- UI presents a local alert history/inbox. No email, push, webhook, OS notification, or external service in the first 4C slice.

### Database placement and migration

- Reuse the existing Market SQLite database and `SqliteMarketDataStore` boundary unless implementation inspection reveals a strong reason to split storage.
- Current Market schema version is 2. If new tables are required, add a forward-only transactional migration to version 3; never rebuild or replace the user's existing Market database.
- Proposed tables: `watchlists`, `watchlist_items`, `local_alert_rules`, and `local_alert_events`.
- Use primary/foreign keys, unique constraints, indexes for watchlist membership and pending alert evaluation, bound SQL parameters, and deterministic ordering.
- Do not store provider credentials, personal identifiers, or remote notification endpoints in these tables.

## 4. Proposed application architecture

`Qt Watchlists / Local Alerts UI → application use cases and read models → Market SQLite repository/store → existing canonical instruments and persisted market bars`

- Add narrow interfaces for watchlist commands/queries and alert-rule commands/queries/evaluation.
- Keep UI independent from SQL and provider implementations.
- Keep alert evaluation a deterministic application/domain operation over a bounded persisted-data query.
- Do not introduce a generic event bus, agent, service process, microservice, cloud database, or background polling framework.

## 5. Initial UI proposal

- Add a dedicated Watchlists workspace entry in the existing MainWindow navigation.
- Show watchlists and canonical members; support create/rename/delete and add/remove actions.
- Allow creating a local alert for a selected canonical instrument using the explicit provider/interval already available in persisted Market data.
- Show rule state and a local alert event history with instrument, condition, threshold, observed close and candle timestamp.
- Provide an explicit “Evaluate saved data” action. Explain that it evaluates only persisted candles and does not fetch fresh data.
- Keep the existing Market Explorer and manual identifier entry workflow intact.

## 6. Required tests

### Domain/application
- Watchlist and membership validation; stable IDs; duplicate membership rejection/idempotency.
- Rule validation for missing identifiers, unsupported condition, non-finite/non-positive threshold.
- Cross-above/cross-below boundaries, equality behavior, gaps in data, duplicate timestamps and deterministic ordering.
- No event when the threshold is not crossed; exactly one event for a given rule/candle even after repeated evaluation.
- Disabled rules do not generate events.
- Evaluation never invokes providers or refresh operations.
- Partial/empty/error data is distinguished from a valid no-trigger result.

### SQLite
- Schema v2 to v3 migration on a populated v2 database preserves all existing instruments, series and bars.
- Fresh database creates the complete schema.
- Foreign keys, uniqueness, deletion behavior, rollback on migration failure and integrity checks.
- Watchlist CRUD and membership round-trip; deterministic listing.
- Rule/event persistence and idempotent event insertion.
- Bounded queries and prepared/bound SQL parameters.

### Qt/UI
- Watchlist CRUD and member add/remove behavior.
- Local alert rule creation, enable/disable and deletion.
- Explicit evaluation updates local event history without network access.
- Empty states and persistence across application restart.
- Market module unavailable state is shown clearly; Economic Explorer and Macro Calendar remain independent.
- Existing 34-test suite and all existing Batch 4A/4B UI behavior remain green.

## 7. Exclusions and safety constraints

- No background polling, timers, hidden refreshes, or automatic provider requests.
- No external notifications, webhook delivery, email, push, or third-party integrations.
- No broker connection, order placement, wallet mutation, or live-trading action.
- No new provider, credential UI, OAuth/session storage, or cloud synchronization.
- No Economic database schema change.
- No dashboard/tiles, FX, market pulse, or Batch 4D scope.
- No new dependency unless source audit demonstrates it is essential.
- Keep all user-visible state local and read-only with respect to provider data; only watchlist/rule/event configuration is mutable.

## 8. Acceptance gates

- Maintainer review of this source audit and proposed implementation boundary before coding.
- Implement only the approved 4C scope on `feature/batch-4c-watchlists-alerts`.
- Update the Batch 4 plan and all five Notion tracking pages at audit, implementation, test and acceptance milestones.
- Add forward-only migration tests if schema v3 is required.
- Exact-head Push and PR CI must pass Configure, Build and Run tests.
- Audit final PR diff for scope and migration safety.
- Keep any 4C PR Draft/Open/Unmerged unless the maintainer separately authorizes otherwise.
- X230 integrated performance profiling remains deferred until after Batch 6 / release-candidate stage.


## 9. Implementation progress (2026-11-30)

- Added `WatchlistData` domain models and deterministic threshold-crossing evaluator. Cross-above means previous close <= threshold and current close > threshold; cross-below means previous close >= threshold and current close < threshold. Candle order is normalized by UTC timestamp; invalid closes/timestamps are ignored by evaluator.
- Added forward-only Market SQLite schema v3 tables: `watchlists`, `watchlist_items`, `local_alert_rules`, and `local_alert_events`. Foreign keys cascade local dependent rows; unique membership and `(rule_id,candle_timestamp_ms)` event keys make writes idempotent.
- Added `SqliteWatchlistStore` and application `WatchlistWorkspace`; explicit evaluation consumes persisted series in 5,000-bar pages, oldest-to-newest, and only inserts local events. No provider, refresh, timer, polling or external notification path is called.
- Added `WatchlistPanel` UI and Main shell tab for watchlist CRUD, canonical membership, local threshold rules, explicit saved-data evaluation and event history.
- Added test targets for domain rules, SQLite persistence/migration, application evaluation and composition-root integration. CI is pending; do not treat the implementation as accepted until full CI and diff audit pass.


## 10. CI failure diagnosis and correction (2026-11-30)

- Workflow `46342360791` and rerun `46355671793` both built successfully; CTest failed only `tst_watchlist_workspace` (36/37 passed).
- The first failure was at the application use-case assertion: `evaluateSavedData()` returned success but left the output `matchedEvents` at zero. Direct persisted catalog/page assertions and direct `evaluateLocalAlert()` assertions passed, confirming the fixture, SQLite persistence, page ordering and threshold-crossing evaluator were correct.
- Root cause: the workspace inserted the evaluated events idempotently but never incremented the caller-provided `matchedEvents` output counter.
- Corrected by adding `events.size()` to `matchedEvents` after successful persistence. The count represents crossings evaluated, so repeated explicit evaluations report the same match count while event storage remains idempotent.
- Fix commit: `463bb63a2fc8631e6d85eda9ddf13000fecddd74`. Push CI run `46359298378` is currently in progress; acceptance remains blocked until full PR CI passes.


## 11. Final CI verification and maintainer acceptance (2026-11-30)

- Exact branch HEAD `c75ff1244fa828834964ab5778de92a106dc77c8` passed GitHub Actions Push run [#46359342988](https://github.com/kaajis-kuy/open-quant-terminal/actions/runs/46359342988) and PR run [#46359349759](https://github.com/kaajis-kuy/open-quant-terminal/actions/runs/46359349759).
- Linux / Qt 6.8.3 Configure and Build succeeded; CTest 37/37 passed, 0 failed.
- The regression fix in `463bb63a2fc8631e6d85eda9ddf13000fecddd74` increments the evaluated crossing count after successful event persistence while preserving idempotent stored history.
- Maintainer explicitly accepted Batch 4C on 2026-11-30. PR #28 remains Draft/Open/Unmerged; acceptance does not authorize merging.
- Next roadmap slice: Batch 4D Dashboard Layout & Market Overview. Source audit is tracked in PR #29; implementation remains blocked pending approval of that audit.
