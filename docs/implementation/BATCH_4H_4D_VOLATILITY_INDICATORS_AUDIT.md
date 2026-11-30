# Batch 4H-4D — Volatility Indicator Family Audit

- Date: 2026-11-30
- Audit branch: `planning/batch-4h-4d-volatility-indicators-audit`
- Base: `feature/batch-4h-4c-active-indicator-management`
- Base commit: `f6eb737f808cd890aafb66f7270f572bb2f1c38f`
- Base CI: GitHub Actions #954 and #955, both Configure/Build/Run tests succeeded for the exact base commit.

## Objective

Extend the current seven-indicator catalog with a first deterministic volatility family. Fincept's public FAQ advertises 50+ technical indicators and explicitly names Bollinger Bands and ATR among examples; the target is broad functional parity over time, not a numeric claim in this batch. Reference: https://platform.fincept.in/faq

## Current OQT baseline (verified in source)

- Registry currently exposes seven definitions: SMA, EMA, WMA, HMA, VWMA, RSI and MACD.
- `IndicatorCategory::Volatility` and `IndicatorPaneKind::Volatility` already exist in the contracts.
- `MarketTechnicalIndicators::calculate()` currently dispatches only Trend and Momentum; Volatility, Volume and PriceChannel return unsupported-category status.
- Generic indicator contracts support multi-output series, parameter metadata, formula versions, chart panes, line/histogram styles and validation.
- Chart rendering currently implements line and histogram for oscillator panes; volatility overlays need a clear mapping to price pane or volatility pane.
- Existing market bars provide OHLCV inputs; formulas must not assume valid volume or valid OHLC for every row.

## Proposed bounded scope: Batch 4H-4D-A — Volatility core

Implement these first four definitions, subject to the implementation PR's detailed formula contract:

1. **True Range (TR)** — high-low and previous-close gap terms; first bar uses high-low; invalid OHLC breaks the relevant run.
2. **Average True Range (ATR)** — Wilder smoothing over TR; period parameter and warm-up unavailable values.
3. **Rolling Standard Deviation** — population/sample convention must be explicitly selected and versioned; close input, bounded period.
4. **Bollinger Bands** — middle SMA plus/minus configurable standard-deviation multiplier; three outputs (upper, middle, lower), aligned to price timestamps.

Initial defaults should follow common charting conventions (ATR 14; Bollinger 20 and 2.0) but must be confirmed against public, independently described formula semantics before implementation. Do not silently mix population and sample standard deviation.

## Design and implementation requirements

- Add a dedicated `MarketVolatilityIndicators` calculator and dispatch only the Volatility category to it; do not enlarge existing trend/momentum calculators.
- Keep calculations deterministic, pure, bounded and independent of providers, persistence, UI widgets and Python.
- Validate strictly chronological timestamps before calculation; preserve one output point per input bar.
- Represent warm-up, invalid or broken input segments as unavailable values, never zero-filled values.
- Reject non-finite OHLC inputs and handle malformed high/low relationships explicitly.
- ATR and rolling windows must reset after invalid input according to a documented contiguous-run policy.
- Bollinger output order and IDs must be stable and declared in registry metadata.
- Formula version identifiers must change when seed, smoothing, standard-deviation convention or gap handling changes.
- Use numerically stable accumulation (prefer long double or a stable rolling method); guard overflow and zero/negative period or multiplier inputs.
- Keep overlay units/scales explicit: Bollinger outputs use price scale and render on the price pane; ATR and standard deviation use an independent volatility pane unless a reviewed UX decision justifies another representation.
- Preserve instance identity, enabled/disabled behavior, edit controls and independent pane visibility/order from 4H-4C.
- Do not add dependencies.

## Acceptance criteria

- Registry exposes the four audited definitions with complete parameter/output metadata and unique IDs.
- Dispatcher returns valid results for each supported volatility definition and rejects unknown/unsupported IDs clearly.
- Results preserve exact input timestamps and output lengths; all finite values are finite and warm-up is unavailable.
- Deterministic fixtures cover hand-calculated sequences, gaps, malformed OHLC, constant prices, zero-range bars, overflow/non-finite values, short history and parameter boundaries.
- Bollinger upper/middle/lower remain ordered when inputs are valid; multiplier zero collapses upper/lower to middle.
- ATR Wilder seed and recurrence are independently verified by fixtures.
- Invalid updates do not corrupt previously valid chart state.
- Tests are authored and registered; no deliberate local/X230 tests before Batch 6. Automatic CI is allowed and must be reported against exact commit SHA.

## Explicit exclusions

- No Stochastic, OBV, VWAP, ADX, Ichimoku, Donchian/Keltner channels or additional trend/momentum families in this slice.
- No 50+ parity claim.
- No area/step/point renderer expansion, pane resizing, crosshair/axis editor or chart persistence.
- No streaming/live data, provider changes, database schema changes, Python analytics, trading signals or order execution.
- No Fincept source/assets/branding/icons/fonts/private datasets or Enterprise-only materials copied.

## Audit findings / risks to resolve before implementation

1. **OHLC validation:** establish whether canonical market normalization already guarantees high >= max(open, close), low <= min(open, close), and high >= low. Calculator must still defend its public contract.
2. **Missing-bar policy:** define whether invalid OHLC resets all volatility windows or only the current output; choose one consistent contiguous-run rule.
3. **TR first sample:** first bar has no previous close; use high-low rather than treating missing previous close as zero.
4. **ATR seed:** explicitly document first ATR as arithmetic mean of the first N valid TR values, then Wilder recurrence.
5. **StdDev convention:** select population or sample standard deviation and encode it in formulaVersion/tests.
6. **Price overlay integration:** multi-output Bollinger bands must be grouped into a single price overlay instance, not accidentally rendered as three independent panes.
7. **Chart scale:** price overlays must not distort the underlying candle scale unexpectedly; confirm current chart min/max behavior and test.
8. **UI labels:** parameter controls should expose period and multiplier with validated bounds and clear units.

## Verification and delivery policy

- Audit-only PR, Draft/Open/Unmerged.
- No local/X230 tests or deliberate test execution before Batch 6.
- GitHub Actions may run automatically; report Configure, Build and Run tests separately for exact head SHA.
- Do not merge any PR without explicit maintainer approval.
