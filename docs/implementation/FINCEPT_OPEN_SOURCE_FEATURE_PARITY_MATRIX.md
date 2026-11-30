# OQT Master Feature-Parity Matrix — Fincept Terminal

**Status:** baseline inventory for ongoing source audit; not a claim of completed parity.  
**Date:** 2026-11-30  
**Target:** independent, self-hosted OQT with feature-level parity against publicly documented Fincept Terminal capabilities.

## 1. Scope and source-of-truth rules

The target is the public Fincept Terminal feature set and publicly documented user-visible behavior, implemented independently in OQT. Fincept's current public README describes an open-source C++20/Qt6 terminal with analytics, AI, data connectors, trading, automation and global-intelligence capabilities. The official FAQ advertises 50+ technical indicators. The public repository and its docs are the primary evidence for open-build functionality.

Fincept also documents a separate private Enterprise edition with proprietary datasets, agentic workflows, real-time feeds and live execution. OQT can implement independent equivalents of publicly described workflows where feasible, but cannot reproduce private source code, proprietary datasets, service entitlements, or undocumented behavior. Do not describe an inaccessible private implementation as reverse-engineered or exactly replicated.

Sources:
- Fincept public repository README: https://github.com/Fincept-Corporation/FinceptTerminal
- Official FAQ and indicator claim: https://platform.fincept.in/faq
- Public getting-started guide: https://github.com/Fincept-Corporation/FinceptTerminal/blob/main/docs/GETTING_STARTED.md
- Public architecture overview: https://github.com/Fincept-Corporation/FinceptTerminal/blob/main/docs/ARCHITECTURE.md
- Public MCP capability catalogue (separate service surface; do not confuse its 201 technical indicators with the chart FAQ's 50+ claim): https://github.com/Fincept-Corporation/fincept-mcp-docs

Where public marketing pages and repository docs conflict about whether a module belongs to the open or Enterprise edition, mark the scope for source audit. The actual open-source repository implementation is the deciding reference for open-build parity.

## 2. Product areas to track

Every row is an independent acceptance area. "Existing baseline" records only capabilities already established in OQT project documentation/source context; it does not mean feature parity is complete.

| Area | Fincept public feature surface | OQT baseline / status |
|---|---|---|
| Workspace | Dashboard, configurable research workspace | Dashboard panel exists; layout/workspace parity requires audit |
| Markets | Market overview, quotes, history, charts, instrument search | Market explorer, overview, bounded chart queries exist; live/realtime depth requires audit |
| Technical analysis | 50+ indicators, interactive charts, timeframes | SMA/EMA foundation; generic contracts and first WMA/HMA/VWMA calculations authored; large parity gap remains |
| Watchlists | Multi-list watchlists and market monitoring | Watchlist workspace/storage baseline exists; full UX parity requires audit |
| Equity research | Fundamentals, statements, valuation, peers, research reports | Not yet fully audited |
| Equity screener | Multi-field market screening and filters | Not yet fully audited |
| Portfolio | Holdings, allocation, performance and risk analytics | Not yet fully audited |
| Portfolio analytics | Optimisation, VaR, Sharpe, drawdown and risk measures | Not yet fully audited |
| News | News aggregation, RSS, sentiment and monitoring | Not yet fully audited |
| Economics | Economic series, global data, macro calendar and official sources | Economic explorer, provider ingestion and macro calendar workflow exist; connector breadth requires audit |
| Data connectors | 100+ sources across market, economic, news and government data | Yahoo/FRED/BLS foundations exist; full connector inventory and parity remain outstanding |
| Derivatives | Options, futures, pricing and derivatives research | Not yet fully audited |
| Surface analytics | Volatility surfaces and related options analytics | Not yet fully audited |
| Fixed income | Bonds, curves and fixed-income analytics | Not yet fully audited |
| Alternatives | Alternative investments and related analytics | Not yet fully audited |
| M&A analytics | Deal and transaction research | Not yet fully audited |
| Relationship map | Entity/ownership relationship exploration | Not yet fully audited |
| Crypto | Crypto market data, derivatives and portfolio views | Not yet fully audited |
| Trading | Paper trading, broker connections and order workflows | Read-only default and explicit mutation controls are architectural requirements; paper-trading feature parity requires audit |
| Algo trading | Strategy creation, execution and monitoring | Not yet fully audited; live mutation remains explicitly gated |
| Backtesting | Historical strategy simulation and performance analysis | Not yet fully audited; point-in-time data and optimizer depth require separate acceptance |
| Quant research | QuantLib suite, ML/factor discovery and research tools | Not yet fully audited |
| Automation | Visual node editor, workflows, MCP tools and scheduled actions | Not yet fully audited |
| Code editor | Embedded code authoring/execution workflow | Not yet fully audited |
| AI assistant | Market assistant, AI chat, research and provider integrations | Not yet fully audited |
| Agentic research | Specialist agents and multi-agent workflows | Public and Enterprise scope must be separated; no exact parity claim |
| Geopolitics | Geopolitical event research and mapping | Not yet fully audited |
| Maritime | Vessel/AIS and maritime intelligence | Not yet fully audited |
| API | REST endpoints for market, fundamentals, news, economics and analytics | Not yet fully audited |
| Import/export | CSV and research data export workflows | CSV export exists for explorer data; full export parity requires audit |
| Platform | Desktop and browser terminal | OQT currently targets native desktop; browser parity is not yet a committed acceptance item |

## 3. Parity acceptance rules

A module is not marked "parity complete" merely because a screen or placeholder exists. Each module needs:

1. A source-backed feature inventory and behavior notes.
2. An OQT architecture/design decision that preserves modular boundaries.
3. Functional implementation, not static mock UI.
4. Data-source/provider contracts and provenance where applicable.
5. Explicit error, empty, stale, partial and degraded states.
6. Deterministic tests and reproducible verification evidence.
7. Security/privacy controls for credentials, external integrations and mutation-capable actions.
8. Documentation and Notion tracker updates.
9. A comparison checklist against the public Fincept behavior.

No copying of Fincept code, assets, branding, icons, fonts or Enterprise-only materials. Reimplement formulas and workflows independently from public documentation and standard mathematical definitions.

## 4. Cross-cutting architecture acceptance

- Modular monolith with explicit bounded contexts and application use cases.
- UI consumes application read models/use cases, not direct database/provider access.
- Market and Economic storage remain separated.
- Python analytics remain isolated behind typed input/output contracts.
- Read-only default; paper/live trading and wallet/order mutations require explicit user control.
- Provider credentials stored securely; logs must not expose secrets.
- Data provenance, timestamps, quality, coverage and stale status visible to users.
- Bounded queries, predictable memory use, cache/retention controls and offline/degraded behavior.
- Stable APIs and versioned schema/migrations.
- Self-hosted operation without dependency on Fincept services.

## 5. Delivery and tracking

The matrix is the master scope inventory. Each product area must be decomposed into auditable batches and linked to:
- a source audit document,
- an implementation document,
- acceptance criteria,
- regression tests,
- roadmap status,
- the five OQT Notion tracking pages.

Do not inflate counts: indicator output lines do not count as separate indicators; a tab without working data/actions does not count as an implemented module; a provider connector counts only when data retrieval, normalization, error handling and provenance work.

Current indicator implementation progress is tracked in:
- `docs/implementation/BATCH_4H_INDICATOR_CATALOG_AND_PANE_ARCHITECTURE.md`
- `docs/implementation/BATCH_4H_2_GENERIC_INDICATOR_CONTRACTS.md`
- `docs/implementation/BATCH_4H_3_TREND_INDICATORS.md`

The OQT target remains full, independently implemented parity with the publicly inspectable Fincept feature surface. Enterprise-only private internals and proprietary data are not represented as accessible source material.
