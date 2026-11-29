# Batch 3 — Economic Data & Macro Research

- Date: 2026-11-29
- Tracking issue: [#25](https://github.com/kaajis-kuy/open-quant-terminal/issues/25)
- Base: Batch 2 accepted head `aae56839e7466eeb74e517888a48b59bbca026cb`
- Branch: `feature/batch-3-economic-macro-research`
- Status: source audit and implementation plan; no Batch 3 feature implementation accepted yet.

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
