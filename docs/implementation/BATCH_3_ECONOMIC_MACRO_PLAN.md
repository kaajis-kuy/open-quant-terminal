# Batch 3 — Economic Data & Macro Research

- Date: 2026-11-29
- Tracking issue: [#25](https://github.com/kaajis-kuy/open-quant-terminal/issues/25)
- Base: Batch 2 accepted head `aae56839e7466eeb74e517888a48b59bbca026cb`
- Branch: `feature/batch-3-economic-macro-research`
- Status: Batch 3A–3D ACCEPTED; Batch 3E implementation, expanded regression coverage, exact-head CI and source-scope audit COMPLETE. Technical acceptance criteria are satisfied. PR #25 remains Draft/Open/Unmerged; no merge is authorized.

## 1. Source audit

### Existing foundations
- `CanonicalObservation` already models period/value, unit, frequency, geography, seasonal adjustment, measure type, currency, base/quote currency, scale multiplier and denominator.
- `Provenance` already declares `providerRelease` and `providerVintage`.
- FRED adapter supports observations and preserves missing values, pagination/truncation and quality warnings.
- FRED request builder supports observation date bounds, units, frequency, aggregation method, output type, real-time start/end, sorting and pagination.
- Economic SQLite store atomically upserts dataset metadata, observations and optional raw provider response; it supports bounded reads, typed explorer queries and a local persisted-dataset catalog.
- Market and Economic data use separate SQLite stores.

### Confirmed gaps
1. Economic SQLite schema v1 persists neither provenance provider release/vintage nor observation real-time/vintage bounds. The current observation natural key has no vintage dimension, so a revision for the same period can overwrite the previous value.
2. FRED adapter currently fills unit and frequency from request context but does not fully normalize geography, seasonal adjustment, measure/currency dimensions or observation-level real-time bounds.
3. FRED orchestration remains provider-specific through `FredPipeline` and `FredEconomicRefreshService`; there is no economic provider capability catalog or provider-neutral economic fetch/discovery port.
4. The existing economic catalog is a local persisted-data catalog, not remote dataset discovery.
5. No canonical macro release/event model or event calendar persistence/query path exists.
6. Cross-provider semantic normalization and contract tests are absent.

## 2. Delivery plan

### 3A — Canonical economic metadata, vintages and revisions
- Define explicit vintage identity and real-time validity bounds for observations.
- Preserve multiple revisions for the same series/period without conflating them.
- Persist `providerRelease` and `providerVintage` provenance.
- Add a deterministic as-of query policy and document latest-vintage behavior.
- Forward-only transactional SQLite migration; legacy records receive explicitly unknown/default vintage metadata, never inferred values.
- Tests: migration preservation, same-period multiple vintages, deterministic as-of/latest selection, idempotent upsert, invalid vintage bounds and raw provenance persistence.

### 3B — Economic provider catalog and provider-neutral port
- Add economic-specific descriptors/capabilities and dataset discovery/fetch request/result contracts.
- Keep provider discovery separate from `ProviderAdapterRegistry` response normalization.
- Adapt FRED as the first provider; refactor refresh orchestration to use the neutral port.
- Tests: fake provider contract, invalid/duplicate descriptor rejection, discovery filtering, cancellation/completion, FRED mock-HTTP integration and existing regression suite.

### 3C — Second economic provider and cross-provider normalization
- Select one provider only after its official API terms, attribution, rate limits, authentication and redistribution conditions are reviewed.
- Implement it behind the same economic provider port.
- Normalize units, frequency, geography, seasonal adjustment, timestamps, missing values and provenance.
- Tests: fixtures, contract parity, known-answer unit conversions, known semantic differences and malformed/partial responses.
- Never assert two series are equivalent solely because their labels look similar.

### 3D — Macro calendar and event model
- Define canonical release/event identity, provider/source, geography, event type, scheduled timestamp and time zone, actual/previous/forecast values, units, status and revision metadata.
- Keep scheduled release events separate from observed economic time-series observations.
- Add provider-neutral ingestion/query and deterministic fixture tests.

## 3. Constraints
- Preserve modular monolith and separate Market/Economic SQLite databases.
- No microservices, server database, Python worker, live trading or unrelated UI expansion.
- No new provider before terms and API review.
- Secrets never enter logs, diagnostics or persisted request metadata.
- No destructive migration or guessed legacy metadata.
- Each cohesive sub-batch receives unit/integration/regression tests and exact-head Push + PR CI.
- Keep PR Draft/open/unmerged; merge requires separate explicit approval.
- Defer integrated X230 build/GUI/database/performance verification until after Batch 6 / release-candidate stage.

## 4. Global exit criteria
- At least two independently implemented economic providers conform to the canonical contract, subject to provider-rights approval.
- Vintage/revision-aware observations can be queried deterministically.
- Macro events are modeled independently from time-series observations.
- Provenance and quality survive normalization, persistence and read queries.
- Exact-head Linux/Qt CI passes Configure, Build and Run tests for every sub-batch.


## 5. Batch 3E — Macro Calendar Application Workflow

### Source audit at 3D accepted head
- Accepted branch head: `4a1a20f9d7728d4a9975f67d0e6f9af1e3238a61`; PR #25 remains Draft/open/unmerged.
- `MacroEventRevision` already validates provider/event/revision identity, offset-aware scheduled/actual/revised timestamps, IANA timezone IDs, finite optional values and event status.
- `SqliteMacroEventStore` already persists revision rows in the existing Economic SQLite schema v3, with a unique provider/event/revision key and bounded SQL paging.
- `MacroEventIngestionService` validates and persists canonical revisions; `AppCompositionRoot` owns the store/service and currently exposes low-level persist/query methods.
- Existing UI contains Market Explorer and Economic Data Explorer workflows only. No Macro Calendar page, application read model, event-centric latest-revision selection or calendar interaction tests exist.
- Current storage query returns revision rows. Paging those rows can split revisions of one logical event across pages; the application must present one effective revision per event, not duplicate calendar entries.
- Existing 3D persistence/migration tests cover v2→v3 preservation and revision coexistence. No new schema migration is justified by the audited 3E requirement.

### Objective
Complete Batch 3's macro-calendar vertical slice: expose persisted canonical macro events through an application-owned, deterministic read model and a read-only Macro Calendar UI. This closes the gap between the 3D event persistence foundation and a usable macro research workflow.

### Included scope
1. **Application query contract**
   - Add a typed `MacroCalendarQuery` / request specification and calendar event read model under `src/application`.
   - Validate required UTC date bounds, optional provider/geography/event-type/status filters, page size/offset and optional as-of timestamp.
   - Return one effective revision per stable (provider ID, event ID) identity.
   - Select the latest revision not later than the requested as-of timestamp; default to the latest known revision. Resolve equal revision timestamps deterministically using revision ID.
   - Apply the scheduled-time window and filters to the effective revision, then sort by scheduled UTC, provider ID and event ID before bounded pagination. Do not page raw revision rows before collapsing identity.
   - Preserve revision ID/time, source URL, status, timezone ID and actual/previous/forecast values in the read model.

2. **Composition boundary**
   - Register the query in `AppCompositionRoot` using the existing Economic SQLite event store.
   - Expose an application query accessor; UI must not access the SQLite store or core persistence classes directly.
   - Preserve independent Market/Economic degraded-mode behavior and return explicit unavailable/database errors.

3. **Read-only Macro Calendar UI**
   - Add a dedicated Macro Calendar tab/page to the existing Qt shell.
   - Provide bounded date-range navigation and useful provider/geography/status filters supported by the query contract.
   - Display event identity/name/type, geography, scheduled timestamp with explicit timezone, actual release time, actual/previous/forecast values and unit, status, and revision freshness.
   - Support deterministic paging, loading/empty/error/unavailable states and safe display of missing values.
   - Keep the workflow read-only. No event editing, live provider, credentials, network refresh, or fabricated demo events.

4. **Documentation**
   - Document application read flow, effective-revision/as-of semantics, timezone rendering, and the explicit absence of a live calendar provider.
   - Update the architecture and user-facing development documentation where appropriate.

### Exclusions
- No new live calendar provider or provider API calls. Any future provider requires a separate terms, attribution, rate-limit, authentication and redistribution review.
- No new database, schema migration, microservice, worker, Python dependency, charting/technical indicator feature, portfolio feature or Batch 4 work.
- No changes to 3A–3D accepted data contracts or destructive rewrites of existing event revisions.
- No X230 manual verification before the post-Batch-6 release-candidate stage.

### Acceptance criteria
- [x] Application query validates malformed/reversed bounds, invalid filters, invalid page sizes/offsets and invalid as-of timestamps before storage access.
- [x] Exactly one effective revision is returned per provider/event identity; older revisions never create duplicate calendar rows.
- [x] As-of selection is deterministic, including equal revision timestamps, and later revisions are excluded from historical as-of queries.
- [x] Scheduled-window filtering uses the selected effective revision; UTC ordering and pagination remain stable across page boundaries.
- [x] Missing numeric values remain missing (not zero); status, source, revision metadata and IANA timezone survive the read model.
- [x] Composition-root integration proves persistence → application query → effective event result using a temporary Economic SQLite database.
- [x] Qt UI tests cover initial state, filters, date-range validation, paging, empty results, unavailable module and query errors; UI is read-only and does not depend on live providers.
- [x] Regression suite confirms 3A–3D provider normalization, vintage/revision storage, BLS limits/attribution, economic migration and macro-event migration behavior remain intact.
- [x] Unit, SQLite integration, composition-root integration and UI regression tests pass; no production database or live external API is used.
- [x] Architecture documentation and all five OQT Notion pages are updated.
- [x] Exact-head GitHub Push and PR workflows both pass Configure, Build and Run tests; final changed-file audit remains within Batch 3 scope.
- [x] PR #25 remains Draft/open/unmerged; no merge was performed.

### Required test matrix
- **Unit:** query specification validation; effective-revision reducer; as-of cutoff; deterministic tie-break; filter semantics; missing values; timezone presentation; stable ordering.
- **SQLite integration:** multiple revisions for one event; several providers/events; same-time revisions; revisions that move scheduled time; page boundaries; empty and bounded result sets; database/query failure handling.
- **Composition integration:** temporary DB initialization; persist revisions; query through application accessor; economic module unavailable while market module remains available.
- **Qt/UI regression:** calendar page construction; date/provider/status/geography filter changes; refresh/reload; next/previous page; empty/error/unavailable states; no write controls.
- **Full regression:** run the complete CTest suite on CI, including all previously accepted 3A–3D tests.

### Implementation boundary
Batch 3E implementation is complete on the existing feature branch. The final exact-head verification and scope audit are recorded below. Batch 4 remains gated until the maintainer records Batch 3 acceptance.


### Final verification record — Batch 3E

- Final exact head: `4c2bd9541ec5fdf2009aa83ce5eb012a30643595`.
- Push workflow [#46284371968](https://github.com/kaajis-kuy/open-quant-terminal/actions/runs/46284371968): SUCCESS — Configure, Build, Run tests; 33/33 passed.
- Pull Request workflow [#46284377169](https://github.com/kaajis-kuy/open-quant-terminal/actions/runs/46284377169): SUCCESS — Configure, Build, Run tests; 33/33 passed.
- PR #25 changed files: 42 cumulative; Batch 3E delta: 17 files, all within the approved application/calendar, existing event persistence/composition, UI, tests and documentation scope.
- Five OQT Notion pages updated: Progress & Session Log, Development Tracker, Testing/Bugs/Verification, Source Code Audit, Architecture & Technical Specs.
- No new provider, database, schema migration, worker, microservice, Python dependency, production database test or live API call.
- PR #25 remains Draft/Open/Unmerged. Batch 4 has not started.


## Batch 3 — ACCEPTED by maintainer (2026-11-29)

- Maintainer confirmation received to proceed after final exact-head verification.
- Final branch head: `f099caa3bd304ae9252824b85c716b9c9b25b074`.
- Exact-head Push workflow #46285284199: SUCCESS — Configure, Build, Run tests; 33/33 passed.
- Exact-head PR workflow #46285291846: SUCCESS — Configure, Build, Run tests; 33/33 passed.
- Batch 3A–3E completion evidence is recorded above. Global Batch 3 exit criteria are met: vintage/revision-aware observations, two economic providers behind the canonical port, provenance/quality preservation, and separate canonical macro event/calendar workflow.
- Five OQT Notion tracking pages updated with final CI evidence and acceptance.
- PR #25 remains Draft/Open/Unmerged. No merge was performed or authorized.
- X230 integrated verification remains deferred until the release-candidate stage after Batch 6.

## Next milestone — Batch 4 source audit

- Batch 3 is accepted; Batch 4 planning/source audit is now unblocked.
- Before implementation, inspect the current repository and roadmap to identify the highest-priority incomplete vertical workflow, existing reusable components, exact gaps, dependency boundaries, acceptance criteria and tests.
- Do not infer Batch 4 scope from the batch number alone. Keep source audit and scope definition separate from implementation; no Batch 4 source changes are authorized until its scope is documented and reviewed.
