# Batch 4H-4F — Price Channel Indicators Source Audit

- Date: 2026-11-30
- Audit branch: `planning/batch-4h-4f-price-channel-indicators-audit`
- Base branch: `feature/batch-4h-4e-volume-indicators`
- Base commit: `7287acc7018408e8b9528c1c0cab802d55798c22`
- Base CI: GitHub Actions #46428914651 and #46428920777; both passed Configure, Build and Run tests for the exact base SHA.

## Objective

Audit the existing OQT PriceChannel category and chart integration seams, then propose a narrow, deterministic price-channel indicator slice. This continues the broader independently implemented technical-analysis catalog. The public Fincept FAQ advertises 50+ technical indicators, but this audit does not claim that either proposed channel is confirmed in the public Fincept source or that a numeric parity threshold has been reached: https://platform.fincept.in/faq

## Current OQT baseline (source inspection)

- `IndicatorCategory::PriceChannel` already exists in `TechnicalIndicatorContracts.h`.
- `IndicatorPaneKind::Price` and `IndicatorScaleKind::Price` are supported by the shared indicator metadata.
- The registry currently has 14 definitions: SMA, EMA, WMA, HMA, VWMA, RSI, MACD, True Range, ATR, Standard Deviation, Bollinger Bands, OBV, Volume SMA and MFI. No PriceChannel definitions are registered yet.
- `MarketTechnicalIndicators` dispatches Trend, Momentum, Volatility and Volume; PriceChannel is not routed.
- `ResearchChartWidget::setPricePaneSeries` validates aligned output timestamps and stores generic multi-series price overlays. MainWindow already routes definitions with `IndicatorPaneKind::Price` to this path.
- Price overlays contribute to the chart's current price min/max calculation. Three-output channel rendering can therefore use the existing price overlay path, but scale behavior and line segmentation need regression coverage.
- Canonical bars contain OHLCV; channel calculations should use finite, valid OHLC and should not require volume.

## Proposed bounded scope: Batch 4H-4F-A

1. **Donchian Channels** (`donchian_channel`): rolling highest high, lowest low and midpoint over a configurable contiguous period. Three aligned outputs: upper, middle and lower.
2. **Keltner Channels** (`keltner_channel`): EMA of close as the middle line, plus/minus a configurable multiplier times Wilder ATR. Three aligned outputs: upper, middle and lower.

These are proposed standard, independently specified formulas. Before implementation, formula versions and exact seed/window conventions must be fixed in the implementation document and known-answer fixtures. Keltner uses the existing ATR semantics (TR first sample = high-low; Wilder ATR seeded by the arithmetic mean of the first N valid TR values) and EMA SMA-seed convention.

## Design and implementation requirements

- Add a dedicated application-layer calculator for PriceChannel indicators; route only `IndicatorCategory::PriceChannel` to it.
- Keep calculations pure, deterministic and independent of providers, persistence, UI widgets and Python.
- Validate strictly chronological timestamps before calculation; preserve exactly one output point per input bar.
- Validate OHLC using finite values and relationships: high >= low, high >= open/close, low <= open/close.
- Invalid OHLC breaks the contiguous rolling-window/ATR/EMA calculation run; never bridge across invalid bars or fill warm-up with zero.
- Donchian requires a complete period of valid OHLC bars; output upper=max(high), lower=min(low), middle=(upper+lower)/2.
- Keltner output requires both a valid EMA middle and valid Wilder ATR for the same timestamp; upper=middle + multiplier*ATR, lower=middle - multiplier*ATR.
- Use bounded integer periods (1..5000 where mathematically valid) and a finite positive multiplier with explicit limits.
- Declare stable output IDs/order, units, price pane/scale, and formula-version strings in the registry.
- Preserve instance identity, enabled/disabled behavior, parameter editing and existing chart alignment contracts.
- No new dependency, schema migration, provider change, live feed, trading signal or order functionality.

## Acceptance criteria

- Registry exposes both definitions with unique IDs and complete parameter/output metadata.
- Dispatcher calculates both definitions and returns explicit invalid status for unsupported IDs/configurations.
- Every result has the exact input length and timestamps; warm-up and invalid segments are unavailable.
- Deterministic hand-calculated fixtures cover Donchian rolling extrema/midpoint, Keltner EMA/ATR composition, gaps, malformed OHLC, flat/zero-range bars, short history, invalid parameters and numeric overflow.
- Channel invariants hold for valid points: upper >= middle >= lower; Donchian middle equals the midpoint of upper/lower.
- Multi-output channel series are routed together to the price overlay and validated atomically; invalid updates do not corrupt the prior valid chart state.
- Tests are authored and registered. No deliberate local/X230 tests before Batch 6; automatic CI is allowed and must be reported for the exact PR head.

## Explicit exclusions

- No Ichimoku Cloud or forward/backward displacement because the current output contract has no offset-aware time-axis model.
- No Parabolic SAR, Supertrend, ADX/DMI, Stochastic, VWAP, additional volume families or additional momentum families in this slice.
- No claim that these two indicators have been confirmed in Fincept's public source; no 50+ parity claim.
- No area/step/point renderer expansion, pane resizing, crosshair/axis editor, chart persistence, streaming, provider/database changes, Python analytics, trading or order execution.
- No Fincept source, assets, branding, icons, fonts, private datasets or Enterprise-only materials copied.

## Audit conclusion

The OQT contracts and price-overlay adapter are sufficient for a bounded Donchian/Keltner implementation without architectural or schema changes. The primary implementation risks are consistent OHLC gap handling, Keltner seed alignment, and preserving three outputs as one active instance on the price pane. Recommend proceeding with the two-indicator slice after maintainer review of this Draft audit PR.

## Verification and delivery policy

- Audit-only PR, Draft/Open/Unmerged.
- No local/X230 tests or deliberate test execution before Batch 6.
- GitHub Actions may run automatically; report Configure, Build and Run tests separately for the exact head SHA.
- Do not merge any PR without explicit maintainer approval.
