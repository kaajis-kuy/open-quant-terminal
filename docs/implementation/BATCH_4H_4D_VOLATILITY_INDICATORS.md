# Batch 4H-4D — Volatility Indicators

## Implemented scope
- True Range (`true_range`): first valid bar uses high-low; subsequent bars use max(high-low, |high-previous close|, |low-previous close|).
- Average True Range (`atr`): Wilder smoothing; initial seed is the arithmetic mean of the first N contiguous valid true-range values.
- Rolling Standard Deviation (`stddev`): population standard deviation (ddof=0), calculated on close.
- Bollinger Bands (`bollinger_bands`): SMA middle band plus/minus multiplier times population standard deviation; outputs upper, middle, lower.

## Data and numerical policy
- One output point is retained per input bar with the original timestamp.
- Invalid OHLC bars (non-finite values, high below low, high below open/close, or low above open/close) are unavailable and break the true-range/ATR contiguous run.
- After an invalid OHLC bar, the next valid bar's True Range uses high-low because there is no valid previous close.
- Close-based standard deviation and Bollinger calculations break on non-finite closes.
- Warm-up values remain unavailable; they are never replaced with zero.
- Non-finite calculated outputs remain unavailable.
- Period bounds are enforced by the registry; Bollinger multiplier is finite and constrained to 0.1–10.
- No external dependencies or provider/database schema changes.

## Chart integration
- True Range, ATR, and Standard Deviation use independent volatility panes.
- Bollinger Bands are a three-output price overlay.
- Existing indicator dispatcher and active-indicator panel expose the registry entries.

## Verification
- Added deterministic tests for registry exposure, gap-aware True Range, Wilder ATR seed/recurrence, population standard deviation, three aligned Bollinger outputs, malformed OHLC run breaks, and parameter rejection.
- Tests are authored and registered in CMake but were not run locally, consistent with the project testing gate before Batch 6.
- GitHub Actions will provide automated verification for the PR head.

## Explicit exclusions
Stochastic, OBV, VWAP, Donchian/Keltner channels, 50+ indicator parity claims, streaming calculations, trade execution, chart styling extensions, and provider/schema changes remain out of scope.
