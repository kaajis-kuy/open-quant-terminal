# OQT Development Roadmap — Full-Feature Baseline

- Date: 2026-11-28
- Status: R1 implementation completed and accepted 2026-11-29; R2 Batch 4A in progress.
- Baseline: main `726cd6892638d6282b6c0aa135081056bde8f1e8`.
- Product rule: full-feature edition first; Lite Edition follows after the baseline is stable and measured.

## Prioritization principles

- Complete vertical slices, not isolated screens.
- Build on current FRED/Yahoo/data contracts without rewriting them unnecessarily.
- Every new feature requires provider/data rights review, tests and observable quality/provenance.
- Keep the core terminal useful without AI, cloud accounts, paid APIs or a GPU.
- Live execution and custody-like capabilities are separate high-risk milestones.
- Avoid speculative infrastructure; benchmark before adding a server database, plugin framework or agent orchestration.

## Roadmap

### R0 — Governance and documentation baseline
**Priority: P0 / prerequisite**
- Decide and publish OQT repository license.
- Establish provider/data licensing review checklist and provider registry metadata.
- Consider main branch protection with required CI checks and review.
- Correct stale `docs/BUILDING.md` and link current test targets.
- Record the final Phase 2 architecture decisions in ADRs after approval.

Exit criteria: license/policy decisions documented; workflow and docs match actual repository; no source-code implementation required for the policy decisions.

### R1 — Application query boundary and first research workflows
**Priority: P1 / COMPLETED — implementation and acceptance verified 2026-11-29**
- [x] Add application-level query/use-case boundaries for existing market and economic read methods.
- [x] Add stored instrument/dataset selection and bounded query requests with deterministic paging.
- [x] Expose refresh task start, status, cancellation and errors through the application boundary.
- [x] Add the navigable Qt shell and Market Explorer, Economic Data Explorer and Macro Calendar entry points.
- [x] Deliver Market Explorer with OHLCV chart/table, typed filters/sorts, source/retrieval/quality metadata, CSV export and refresh/cancel controls.
- [x] Deliver Economic Data Explorer with dataset metadata, observation chart/table, typed filters/sorts, source/retrieval/quality metadata, CSV export and refresh/cancel controls.
- [x] Verify provider clients with local mock HTTP servers and persistence/query workflows with deterministic fixtures and temporary SQLite databases.

Exit criteria:
- A user can select a supported symbol/series, load persisted data, refresh when configured, cancel a request, and see provenance/quality.
- UI never calls a provider client or SQLite store directly.
- Both workflows work without live API access in CI through fixtures/mock server.

### R2 — Shared research UI and market workspace
**Priority: P2**
- Reusable chart/table/time-range controls.
- Instrument search/catalog and provider capability display.
- Watchlists and local alerts.
- Dashboard layout and reusable tiles.
- Market overview, FX rates and market pulse as data coverage permits.

Exit criteria: user can create/manage watchlists and compose a simple market dashboard from persisted provider data.

### R3 — Expanded economics and macro research
**Priority: P2**
- Economic provider catalog and dataset search.
- Add providers one at a time (e.g. World Bank, IMF, OECD, ECB, national statistics) after terms and API contracts are checked.
- Economic calendar and event model.
- Cross-provider dataset identity, units, frequency, vintage/revisions and geography normalization.

Exit criteria: at least two independently implemented economic providers conform to canonical dataset contract, with provenance and data-quality tests.

### R4 — Equity research and screening
**Priority: P3**
- Instrument/company identity and symbol mapping.
- Fundamentals, statements, ratios, corporate actions, earnings and dividends.
- Valuation/DCF tools with transparent assumptions.
- Screener criteria and reproducible result snapshots.
- Company overview and peers/ownership/news only where reliable data sources exist.

Exit criteria: one end-to-end equity research workflow with source attribution, currency/unit handling and deterministic calculations.

### R5 — Portfolio analytics
**Priority: P3**
- Local portfolio ledger, positions/lots and transactions.
- Import/export with schema validation.
- Valuation, allocation, returns, drawdown, correlation and risk summaries.
- Corporate action and FX treatment documented.
- No broker credentials required for manual/imported portfolios.

Exit criteria: portfolio metrics reconcile to ledger inputs and are covered by deterministic test fixtures.

### R6 — Derivatives and fixed-income analytics
**Priority: P4**
- Instrument/contract definitions and curve data.
- Options chain and payoff analytics.
- Pricing/scenario/Greeks where model assumptions are explicit.
- QuantLib integration only after build/package/licensing compatibility review.
- Surface analytics and fixed-income/credit analytics.

Exit criteria: model calculations have known-answer tests, input validation and visible assumptions.

### R7 — Backtesting and strategy research
**Priority: P4**
- Event/time-series data alignment and survivorship/look-ahead safeguards.
- Strategy definition and deterministic simulation.
- Fees, spread, slippage, fills, corporate actions and position sizing.
- Performance/risk metrics, Monte Carlo and walk-forward/optimization.
- Paper-trading adapter and deployment monitoring after simulator validation.

Exit criteria: reproducible backtests from immutable input snapshots with no look-ahead leakage in tested cases.

### R8 — News, calendar and alternative intelligence
**Priority: P5**
- News/RSS ingestion, deduplication, classification and search.
- Event calendar and macro releases.
- Geopolitical, maritime and relationship mapping only with defensible data sources.
- Crypto/prediction/alternative asset views as optional provider modules.

Exit criteria: feed provenance, timestamp normalization, deduplication and stale-source behavior tested.

### R9 — Python analytics, notebooks and AI/automation
**Priority: P5 / optional capability**
- Isolated Python worker and versioned IPC.
- Statistical and econometric packages selected per use case.
- Notebook/report workflow and reproducible analysis artifacts.
- Optional LLM provider router, assistant tools and MCP integration.
- Agent workflows only after application APIs are stable and permissions are defined.

Exit criteria: worker crash/timeout/cancellation cannot crash UI; reproducible analytics results; AI features remain optional and cannot silently initiate trades.

### R10 — Advanced workspace, connectors and packaging
**Priority: P6**
- Data source catalog and connection profiles.
- Local files, notes, report builder, export and saved layouts.
- Plugin/connector extensibility if supported by real requirements.
- Packaging, upgrade/migration and backup workflows.
- Security review and telemetry/privacy controls.

Exit criteria: reproducible install/update, documented backups and secure credential lifecycle.

### R11 — Live execution (separate gated milestone)
**Priority: P6 / high risk**
- Only after paper trading, broker sandbox, order risk controls and account security are independently reviewed.
- Explicit live-mode switch, per-order confirmation policy, audit trail, kill switch and reconciliation.
- Provider/broker terms and regulatory implications reviewed.
- Never enabled by default and never required for the core research terminal.

Exit criteria: independent security and operational sign-off; paper/sandbox evidence; no automatic live trading enabled by installation.

### R12 — Lite Edition
**Priority: after full-feature baseline**
- Measure CPU, RAM, startup time, storage growth and query latency on ThinkPad X230.
- Define feature profiles and data-retention limits.
- Keep domain contracts and stored data compatible with full edition.
- Disable/substitute optional workloads, not fork core logic.

Exit criteria: measured resource targets and a documented compatibility matrix.

## First implementation slice recommendation

R1 is completed and accepted. Its application query boundaries, bounded reads, catalog selection, refresh/cancellation contract, Market and Economic Explorer workflows, provenance/quality display, mock-provider tests and temporary-SQLite integration coverage are implemented. Batch 4A reconciles this roadmap and extracts the shared chart presentation component for reuse in later R2 workspace views.

Do not start with AI agent orchestration, broker execution, a giant dashboard, a microservice split or a database migration to TimescaleDB.

## Dependencies and gating

- R0 must precede public distribution and new external data providers.
- R1 depends on current market/economic storage read methods and refresh services.
- R2 depends on R1's query/read models and chart data contract.
- R3 expands canonical economic data only after R1's dataset query contract is stable.
- R4/R5 depend on instrument identity and provider/data licensing.
- R6 depends on validated market/fundamental inputs.
- R7 depends on data integrity, point-in-time data and explicit execution assumptions.
- R9 depends on stable application APIs and a worker isolation contract.
- R11 depends on independent security review and is not part of the first feature parity milestone.
- R12 depends on a stable full-feature baseline and measured profiling.

## Definition of done per roadmap task

- Focused feature branch and small PR.
- Source audit before changes.
- Tests appropriate to the module, with no live credentials in ordinary CI.
- Build and test results on exact PR head.
- Final static review and explicit merge approval.
- Notion progress/tracker/audit/architecture/testing updated.
- No claim of feature parity until each acceptance criterion is demonstrated.



## R1 completion and evidence — 2026-11-29

R1 exit criteria are met:
- Market and Economic Explorer screens consume application query/read models; UI has no direct provider-client or SQLite-store dependency.
- Stored catalog selection and bounded, deterministic query paging are available.
- Refresh start, completion, cancellation and error states are surfaced through the application task boundary.
- Both explorers display canonical provenance (source and retrieval time) and quality state when present.
- Provider client tests use local mock HTTP servers; query, refresh-service and persistence tests use deterministic fixtures and temporary SQLite databases.
- MainWindow tests cover navigation, catalog selection/paging, filters/sorts, bounded explorer paging, chart views, refresh/cancel/failure and module-degraded behavior.
- Macro Calendar is delivered as an additional read-only application workflow in Batch 3E.
- Batch 3 implementation and final documentation sync were accepted after exact-head Push and PR CI passed with 33/33 tests. Batch 4A adds a separate reusable-chart regression target and must pass its own exact-head CI before 4A acceptance.

R1 completion does not mean R0 governance is complete; repository license and other R0 policy decisions remain separate prerequisites for public distribution/new provider onboarding.

## Confirmed product objective — maximum practical feature parity

**Accepted on 2026-11-28:** OQT targets the maximum practical functional feature parity with Fincept Terminal across its broad product surface, not only quant trading. The roadmap therefore covers market/economic research, dashboards, screening/equity research, portfolio, derivatives, backtesting/algo trading, crypto/alternative markets, news/intelligence, AI/agents/MCP, and workspace/data tooling, subject to per-domain audits, lawful provider/data access, and technical feasibility.

R1 (Market Explorer + Economic Data Explorer) is the first foundation slice, not the final scope. Continue through the domain milestones and add follow-up work where the parity inventory reveals gaps. Full Feature Edition is the primary product and is built first; Lite Edition follows only after the full-feature baseline is stable and measured.

Feature parity is assessed by demonstrated user workflows and acceptance criteria, not by matching directory names or counting screens. Enterprise-only Fincept capabilities and third-party provider access must be treated as separate entitlement/legal verification items; OQT must implement its own lawful equivalents where possible.


## Batch 4F audit status — 2026-11-30

- Batch 4E was explicitly accepted by the maintainer on 2026-11-30; PR #31 remains Draft/Open/Unmerged.
- Batch 4F source audit is recorded in [BATCH_4F_MARKET_OVERVIEW_PULSE_AUDIT.md](implementation/BATCH_4F_MARKET_OVERVIEW_PULSE_AUDIT.md), PR [#32](https://github.com/kaajis-kuy/open-quant-terminal/pull/32).
- Audit finding: current application query/read models cover one persisted market series at a time; no cross-instrument Market Overview read model exists.
- Recommendation: bounded, deterministic, local persisted-data Market Overview & Pulse with provenance, candle/retrieval timestamps, quality and honest stale/empty states.
- FX remains deferred pending a separate source, terms, attribution, rate-limit and redistribution review. Current Yahoo descriptor declares historical OHLCV for equity/ETF/index only.
- PR #32 is documentation-only and remains Draft/Open/Unmerged. No implementation has started; await explicit maintainer approval.


## Batch 4F implementation status — 2026-11-30

- The maintainer approved the Batch 4F audit and implementation scope after both audit CI workflows passed.
- Implementation PR: [#33 — Local Market Overview & Pulse](https://github.com/kaajis-kuy/open-quant-terminal/pull/33), branch `feature/batch-4f-market-overview-pulse`.
- Added application-level `MarketOverviewQuery`: deterministic provider/instrument/interval ordering, hard 1..50 item bound, local injected series loader, last/previous close and guarded percentage-change calculation.
- Added a fifth native Qt dock panel. It shows up to 20 entries from the first 50 local catalog entries, including last close, change, provider, interval, currency, candle UTC, retrieval UTC and quality/status. Explicitly labelled persisted data / NOT LIVE.
- Added QSettings layout migration from the previous four-panel layout to include the new overview panel while retaining saved visibility/order choices.
- Added query tests for change calculation, zero previous close, empty/unavailable series, deterministic bounds/order, partial quality; dashboard tests cover the new dock, reset, visibility and legacy layout migration.
- No Market schema migration, FX, new provider, network polling, streaming, broker/trading/wallet action or third-party dependency.
- Implementation HEAD before documentation sync: `13c31038e53ae3b53bf1e6f98825e03f5f8dd690`.
- Verification: exact-head Push and PR CI are pending/in progress; no passing implementation test result is claimed yet. PR #33 remains Draft/Open/Unmerged.


## Batch 4F verification — 2026-11-30

- Implementation PR [#33 — Local Market Overview & Pulse](https://github.com/kaajis-kuy/open-quant-terminal/pull/33), exact verified code HEAD `5fc10e4095dd4822aea8d10aeade27bfa18a4122`.
- Fixed a test-isolation issue in `hiddenTilesAreRestoredFromSettings()` by clearing QSettings before setting up the legacy-layout scenario. This prevents a prior test's persisted layout version/dock state from contaminating the test.
- Exact-head Push CI run [#46377047119](https://github.com/kaajis-kuy/open-quant-terminal/actions/runs/46377047119) and PR CI run [#46377054078](https://github.com/kaajis-kuy/open-quant-terminal/actions/runs/46377054078) both SUCCESS.
- Linux / Qt 6.8.3: Configure and Build succeeded; CTest 39/39 passed, 0 failed, on both workflows.
- PR #33 remains Draft/Open/Unmerged pending explicit maintainer acceptance; no merge was performed.


## Batch 4H progress — 2026-11-30

- Batch 4H audit recommended a deterministic moving-average overlay foundation; maintainer approved SMA/EMA-only scope.
- Implementation adds pure SMA/EMA calculations and configurable Market Explorer overlays over the bounded, ascending Market chart query.
- Calculation regression tests and UI/widget tests are authored but not executed. Verification is intentionally deferred until after Batch 6; no passing build/test claim is made.
- See `docs/implementation/BATCH_4H_MARKET_INDICATORS_IMPLEMENTATION.md` and `docs/implementation/SIX_BATCH_EXECUTION_PLAN.md` for scope and details.


## Batch 4G / 4H parity review — 2026-11-30

- Batch 4G source-level review found no blocker in independent chart date ranges, ascending chronological queries, 5,000-row bounds, truncation/status/provenance reporting and application query boundaries. Tests remain unexecuted until after Batch 6; do not mark runtime-verified.
- Batch 4H SMA/EMA is only the first indicator foundation. Revised parity target: at least 50 named selectable technical indicators, grouped by trend, momentum, volatility, volume and price/channel, with multi-output contracts, overlay/oscillator panes, configurable parameters, warm-up/missing-data semantics and deterministic tests.
- Public Fincept FAQ advertises 50+ indicators; public EquityTechnicalMath source currently exposes at least 20 named calculation families. OQT will implement independently, not copy Fincept code/assets/branding. Detailed evidence and staged plan: `docs/implementation/BATCH_4G_STATIC_VERIFICATION_AND_4H_FINCEPT_PARITY.md`.

## Batch 4H-2 progress — 2026-11-30

- Added generic indicator definition/configuration/result/output-series contracts and explicit price/indicator/volume pane model in `src/application/TechnicalIndicatorContracts.h`.
- Added strict validation for parameter schemas, parameter values, output cardinality, unique declared outputs, finite-or-unavailable values, and exact strictly chronological timestamp alignment.
- Migrated `ResearchChartWidget` price overlays to generic output series. Existing SMA/EMA UI remains compatible through an adapter; generic price-series updates are rejected atomically if timestamps do not align.
- Added deterministic contract and chart-alignment test sources and registered `tst_technical_indicator_contracts` in CMake. Tests for this slice have not been intentionally run.
- Static documentation: `docs/implementation/BATCH_4H_2_GENERIC_INDICATOR_CONTRACTS.md`.
- Workflow #881 was automatically triggered by a prior push and completed Configure, Build and CTest successfully on documentation-only commit `1433f9b`; it does not verify the later 4H-2 implementation commits. Full verification remains deferred until after Batch 6.
- Next: Batch 4H-3 indicator registry and WMA/HMA/VWMA formulas, then multi-output momentum indicators and independent panes. The 50-definition target remains a target, not implemented parity.

## Fincept master parity inventory — 2026-11-30

- Added `docs/implementation/FINCEPT_OPEN_SOURCE_FEATURE_PARITY_MATRIX.md` as the master inventory across markets, technical analysis, watchlists, equity research, screeners, portfolio/risk, news, economics, data connectors, derivatives, fixed income, crypto, trading, backtesting, quant research, automation, AI, geopolitics, maritime, API and workspace capabilities.
- Target is parity with publicly inspectable Fincept features. Publicly documented Enterprise/private-only internals and proprietary datasets are explicitly separated; no claim of access or exact replication is made.
- Conflicting public marketing/FAQ/repository edition descriptions are marked for source audit; repository implementation is the deciding reference for open-build parity.

## Batch 4H-3 initial trend indicator slice — 2026-11-30

- Added registry definitions for SMA, EMA, WMA, HMA and VWMA with parameter schemas, defaults and bounds.
- Added pure generic-result calculations for WMA/HMA/VWMA; SMA/EMA are adapted from the existing calculation module. VWMA resets on missing/invalid/negative volume; all outputs remain timestamp-aligned and preserve unavailable warm-up values.
- Added deterministic test source and CMake target for registry membership, known answers, warm-up, missing-volume reset, invalid parameters and timestamp alignment. Tests are authored but not intentionally executed.
- Details: `docs/implementation/BATCH_4H_3_TREND_INDICATORS.md`. Five of the target 50 named indicators are now represented in the registry/calculation layer; catalog UI and chart integration for WMA/HMA/VWMA remain outstanding.


## Batch 4H-4A — Momentum calculation foundation (2026-11-30)

- Registry now includes RSI and MACD definitions. RSI uses Wilder smoothing and a fixed 0..100 scale; MACD exposes MACD, signal and histogram outputs.
- Added `MarketMomentumIndicators` with contiguous-run EMA seeding, warm-up optionals, explicit parameter validation and timestamp-aligned multi-output results.
- Added `tst_market_momentum_indicators` for RSI known-answer/warm-up, MACD output alignment and invalid fast/slow periods. Tests are authored only and have not been executed.
- This is calculation-layer progress only: no UI integration, independent oscillator pane or histogram renderer yet. See `docs/implementation/BATCH_4H_4_MOMENTUM_INDICATORS.md`.
- Verification remains deferred until after Batch 6; no build/test/CI pass is claimed.


## Batch 4H-4B — Indicator catalog UI and oscillator panes (2026-11-30)

- Added registry-driven Trend/Momentum dispatcher and Market Explorer catalog panel with generated parameter controls, multiple instances, enable/disable and remove actions.
- Integrated SMA/EMA legacy controls through the dispatcher; WMA/HMA/VWMA/RSI/MACD are selectable from the catalog.
- Added independently scaled oscillator panes and MACD histogram rendering. Price and pane series are checked for exact timestamp alignment.
- Added UI, dispatcher and chart pane test sources; not intentionally executed. Runtime verification remains deferred until after Batch 6.
- Current catalog has seven definitions only; not a claim of 50+ parity. See `docs/implementation/BATCH_4H_4B_INDICATOR_CATALOG_AND_PANES.md`.
