# Batch 4B — Catalog Search & Provider Capability Discovery: Source Audit

- Audit date: 2026-11-29
- Source baseline: Batch 4A exact-head `bca4ca1334ba287972dd3322a21b9c8bd7aef127`.
- Planning branch: `planning/batch-4-market-workspace`.
- Status: Source audit accepted by maintainer on 2026-11-30; implementation in progress.
- Depends on: Batch 4A accepted with Push #46288349925 and PR #46288355116; both passed Configure, Build and 34/34 tests.
- PR #26 remains Draft/Open/Unmerged. Batch 3 PR #25 remains Draft/Open/Unmerged.

## 1. User workflow and objective

Make the existing locally persisted Market and Economic catalogs searchable from their explorer screens, and expose provider capabilities/coverage in a truthful, inspectable way. Users must be able to find stored instruments/datasets without manually paging through long selectors, and understand which provider operations/intervals/frequencies and access conditions are represented by the application.

This is local catalog discovery, not remote provider or dataset discovery. The UI must distinguish:
- data already persisted locally;
- provider capabilities declared by the application;
- data that can be fetched only when provider configuration/terms permit it;
- capabilities or coverage that are unknown/not declared.

## 2. Verified existing foundations

### 2.1 Persisted catalog query path

- `src/application/CatalogQueries.h`: `MarketInstrumentCatalogQuery` and `EconomicDatasetCatalogQuery` accept a search string, validate page size (1..500) and non-negative offset, trim search text and delegate to injected loaders.
- `src/core/data/CatalogData.h`: market catalog entries already carry provider/instrument/provider symbol/interval/currency, candle count, latest candle timestamp, source URL, retrieval timestamp, quality status and partial/truncated flags. Economic entries carry provider/dataset/schema version, observation count, earliest/latest period, source URL, attribution ID, retrieval timestamp, quality status and partial/truncated flags.
- `src/core/storage/SqliteMarketDataStore.cpp`: `loadInstrumentCatalog` performs a bounded aggregate query over `market_series` + `market_bars`; search matches provider ID, instrument ID, provider symbol and interval. Bound parameters are used; results have stable provider/instrument/interval ordering and one-extra-row pagination.
- `src/core/storage/SqliteCanonicalDatasetStore.cpp`: `loadDatasetCatalog` performs a bounded aggregate query over `economic_datasets` + `economic_observations`; search matches provider ID and dataset ID. Bound parameters, stable provider/dataset ordering and one-extra-row pagination are already present.
- `src/app/AppCompositionRoot.cpp`: wires both application catalog queries to their respective existing SQLite stores. No remote request is made by catalog loading.
- Existing catalog metadata is already persisted and mapped into the catalog read models; 4B should expose the relevant subset rather than invent another catalog schema.

### 2.2 Current UI gap

- `src/app/MainWindow.cpp`: Market and Economic catalog selectors and Previous/Next paging controls already exist.
- `loadMarketCatalogPage` and `loadEconomicCatalogPage` currently call the query APIs with an empty search string and page size 500.
- The selector labels currently show only a subset of fields (market provider symbol/interval/provider/candle count; economic dataset/provider/observation count). They do not provide a search input or a dedicated metadata/capability detail view.
- Selection fills the existing manually editable provider/instrument/interval or provider/dataset fields. This workflow should remain available for advanced/manual entry, but the stored catalog should become easy to search.
- `tests/tst_main_window.cpp` covers selector population, selection-to-input wiring and paging. It does not cover user-facing catalog search, search reset/debounce, search-specific pagination, or metadata/capability presentation.

### 2.3 Provider capability foundations

- `src/application/ProviderCatalog.h`: market `ProviderDescriptor` contains display name, attribution, terms URL, authentication type, availability, operations, asset classes, supported intervals and historical-range support. `ProviderCatalog` validates/registers descriptors and can query providers by operation.
- `src/application/EconomicProviderCatalog.h`: economic descriptors contain display name, attribution, terms URL, authentication, availability, operations, frequencies, date-range support, vintage support and dataset-discovery support.
- `src/app/AppCompositionRoot.h`: exposes const getters for both catalogs.
- `src/app/AppCompositionRoot.cpp`: registers Yahoo Finance as enabled for historical OHLCV, equity/ETF/index and intervals 1d/1wk/1mo; registers BLS as enabled, unauthenticated, monthly observations and no dataset discovery; registers FRED as API-key-required/configuration-required, with daily/weekly/monthly/quarterly/annual observations, date ranges and vintage support, but no dataset discovery.
- Existing tests `tests/tst_provider_catalog_and_port.cpp` and `tests/tst_economic_provider_port.cpp` cover descriptor validation, capability lookup, duplicate registration and availability filtering.
- These catalogs are application-owned static declarations; they are not a remote capability negotiation protocol and should not be described as exhaustive provider coverage.

## 3. Confirmed gaps

1. No search controls are present for either persisted catalog.
2. Catalog search parameters are not passed from the UI, despite the application and SQLite layers already supporting them.
3. The current selectors do not expose the persisted source/freshness/quality/partial/truncated metadata that their read models already provide.
4. The existing provider capability catalogs are not presented in the explorer UI.
5. Provider availability and authentication conditions need clear labels: for example, FRED is registered but requires API configuration; BLS is registered as enabled. Do not imply all registered providers are currently fetchable in the same way.
6. There is no provider dataset-discovery support declared for FRED or BLS; local catalog contents must not be conflated with remote provider catalog coverage.
7. Search behavior around SQL LIKE wildcard characters (% and _) is not explicitly specified or tested. Define literal-substring versus wildcard semantics before changing the SQL query; preserve parameter binding and deterministic ordering.
8. Search interaction and paging state must be independent between Market and Economic catalogs. A new search must reset its offset to zero and update Previous/Next state correctly.

## 4. Proposed 4B implementation boundary

### Included
- Add one search field per catalog with clear/reset behavior and stable object names for tests.
- Wire trimmed search text into the existing application catalog query APIs.
- Reset pagination to offset 0 whenever the search changes; keep independent search text and offsets for Market and Economic.
- Avoid excessive SQL calls while typing: choose and test a small debounce interval, or use explicit submit if that is simpler and more deterministic. Do not add timers to the domain/application layer.
- Preserve bounded page size and one-extra-row pagination.
- Define and test search matching semantics, including case handling and literal treatment of `%` and `_` if they are not intended as wildcards.
- Expose useful catalog metadata: source/provider attribution, retrieval time/freshness, latest market candle or economic period range, quality status, and partial/truncated indicators. Do not display local filesystem paths or credentials.
- Add a compact provider capability/details presentation backed by the existing market/economic provider catalogs. Include declared operations, asset classes, intervals/frequencies, authentication requirement, availability state, attribution and terms link where available.
- Keep provider metadata separate from persisted catalog membership. If no descriptor exists for a stored provider ID, show capability as unknown rather than guessing.
- Keep the UI read-only; no new provider, network discovery, polling, schema or database.

### Excluded
- Remote provider/instrument/dataset search or automatic provider discovery.
- New providers, provider API calls, credential management or OAuth/session flows.
- Watchlists, alerts, dashboard tiles, market overview, FX and market pulse (later slices).
- New persistence schema or migration unless the source audit during implementation proves a specific missing field.
- Generic shared search framework or speculative table/time-range abstraction.

## 5. Architecture and implementation guidance

`Qt MainWindow search/details controls → existing application catalog query + provider catalog read-only getters → existing Market/Economic SQLite catalog query and static application descriptors`.

- UI must not access SQLite stores or provider clients directly.
- Keep Market and Economic database availability independent; failure of one catalog must not disable the other.
- Keep provider capability declarations application-level and provider-neutral; do not couple the UI to Yahoo/FRED/BLS concrete provider classes.
- Keep search text out of SQL string interpolation; use bound parameters.
- Preserve the current manual identifier inputs and catalog selection workflow.
- Avoid adding a new dependency.

## 6. Required tests

### Application/query and SQLite
- Empty, whitespace-only and trimmed search.
- Match each documented searchable field (market provider ID/instrument ID/provider symbol/interval; economic provider ID/dataset ID).
- No-match results are successful empty pages, not errors.
- Search + first/next/exhausted page behavior, stable ordering and bounded limits.
- Literal wildcard behavior for `%` and `_` as decided by the specification.
- Query errors remain distinct from empty results.
- No network/provider invocation during local catalog search.

### Capability descriptors
- Render registered market and economic provider descriptors.
- Show enabled versus requires-configuration/disabled/terms-review distinctly.
- Show declared intervals/frequencies, operations, asset classes, authentication, attribution and terms URL.
- Unknown provider descriptor is represented as unknown, never fabricated.
- Dataset discovery flags are displayed accurately; do not imply remote discovery when false.

### Qt/UI
- Search controls are present and independent.
- Editing/clearing search refreshes the correct catalog and resets its page offset.
- Search does not alter the other catalog's query/page state.
- Previous/Next controls and page labels track the filtered result set.
- Selecting a result fills existing explorer identifiers.
- Catalog details/capability view shows metadata and explicit unknown/unavailable states.
- Market catalog failure does not disable Economic catalog, and vice versa.
- Existing refresh, explorer, Macro Calendar and chart tests remain green.

## 7. Acceptance gates

- Source audit and this proposed boundary reviewed before implementation.
- Implementation remains on a new 4B feature branch stacked on the Batch 4 planning branch; do not modify PR #25.
- Update the Batch 4 plan and all five Notion tracking pages before/after implementation.
- Exact-head Push and PR CI must pass Configure, Build and Run tests.
- Final PR diff audit confirms only 4B scope.
- PR remains Draft/Open/Unmerged unless the maintainer separately authorizes otherwise.
- X230 integrated verification remains deferred until after Batch 6 / release-candidate stage.

## 8. Acceptance gate — satisfied

The maintainer approved the proposed 4B implementation boundary on 2026-11-30. Implementation proceeds on the dedicated branch `feature/batch-4b-catalog-discovery`.


## 9. Implementation progress (2026-11-30)

- Maintainer approved implementation according to this audit.
- Search contract: trimmed, case-insensitive literal substring; `%`, `_` and backslash are escaped and treated as literal characters, not SQL wildcards.
- UI work: independent explicit-submit search controls for Market and Economic catalogs; each search resets its own offset to zero; persisted provenance/freshness/quality/partial metadata and provider descriptor details are presented separately.
- Provider capability presentation uses only existing application-owned descriptors. Missing descriptors remain explicitly unknown; no remote discovery is implied.
- Current validation status: implementation and test coverage in progress; CI not yet verified.


## 10. Implementation and exact-head verification (2026-11-30)

- Implementation is present on `feature/batch-4b-catalog-discovery`: independent explicit-submit Market/Economic local catalog search, per-catalog offset reset, bounded pagination, persisted provenance/freshness/quality/partial/truncated metadata, and read-only capability details from existing descriptors.
- Search uses trimmed, ASCII case-insensitive literal substring matching. SQL values remain bound; backslash, `%` and `_` are escaped as literal characters. Ordering remains deterministic.
- Unknown provider descriptors are displayed as unknown. No remote discovery, new provider, credential UI, schema, database, polling or out-of-scope workspace feature was added.
- Exact branch HEAD verified by Push CI checkout: `05bbd55c8e1e2d82309c0052af275e1abf055ba5`.
- Push workflow #46292878412: Configure, Build and Run tests SUCCESS; 34/34 tests passed, 0 failed.
- PR workflow #46292883104: Configure, Build and Run tests SUCCESS; PR merge checkout included head `05bbd55c8e1e2d82309c0052af275e1abf055ba5` on accepted base `bca4ca1334ba287972dd3322a21b9c8bd7aef127`; 34/34 tests passed, 0 failed.
- Implementation/CI verification is complete; final maintainer acceptance remains a separate gate. PR #27 remains Draft/Open/Unmerged. X230 verification remains deferred until after Batch 6 / release-candidate stage.


## 11. Backslash regression test and corrected exact-head verification (2026-11-30)

- A final test-hardening change added explicit Market and Economic backslash literal-search coverage.
- The first PR CI run #46296625294 correctly failed in the Economic fixture: after changing the dataset identifiers, its observations still carried the original fixture identifiers. Configure and Build passed; 33/34 tests passed.
- Corrected the test fixture so every observation uses the same providerId and datasetId as its containing dataset. Production code was not changed by this correction.
- Fix commit: `f77d099d63328f2516b2bcf9c6e3efad70c24654`.
- PR CI run #46299763395 checked out merge commit `1c3057f`, containing fix commit `f77d099d63328f2516b2bcf9c6e3efad70c24654` merged into accepted Batch 4A baseline `bca4ca1334ba287972dd3322a21b9c8bd7aef127`.
- Configure: SUCCESS. Build: SUCCESS. Run tests: SUCCESS — 34/34 passed, 0 failed (CTest total 11.92 seconds).
- This supersedes the earlier in-progress/initial verification notes above for the corrected test commit. Batch 4B is ready for explicit maintainer acceptance; PR #27 remains Draft/Open/Unmerged. No merge performed. Batch 4C remains blocked until acceptance.


## 12. Maintainer acceptance (2026-11-30)

- Batch 4B explicitly accepted by maintainer after final PR CI verification.
- Latest documentation HEAD `ccf3c3f7b7f3954ea67ca5ab62bcbfca8cb79990` passed PR workflow #46340186205: Configure, Build and Run tests all SUCCESS; CTest 34/34 passed, 0 failed.
- PR #27 remains Draft/Open/Unmerged. No merge performed.
- Batch 4C is authorized to begin on the separate branch `feature/batch-4c-watchlists-alerts`, created from accepted Batch 4B HEAD. Its scope is Watchlists and Local Alerts; 4C starts with a separate source audit and design.
