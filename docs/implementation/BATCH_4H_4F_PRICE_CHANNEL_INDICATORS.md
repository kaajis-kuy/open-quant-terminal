# Batch 4H-4F — Price Channel Indicators

## Scope
Implemented two independently calculated price-channel indicators:
- Donchian Channels (donchian_channel): rolling highest high, lowest low, and midpoint.
- Keltner Channels (keltner_channel): EMA(close) middle line with Wilder ATR bands.

## Formula and conventions
### Donchian Channels
For each contiguous valid OHLC segment and rolling period N:
- Upper = maximum high over the last N bars.
- Lower = minimum low over the last N bars.
- Middle = Lower + (Upper - Lower) / 2.
- First output appears only after N valid contiguous bars.

### Keltner Channels
For each contiguous valid OHLC segment:
- Middle = EMA(close, N), seeded with the arithmetic mean of the first N closes.
- True Range = max(high-low, abs(high-previous close), abs(low-previous close)); the first bar after a gap uses high-low.
- ATR uses Wilder smoothing, seeded with the arithmetic mean of the first N valid True Range values.
- Upper/Lower = EMA ± multiplier × ATR.
- Defaults: period 20, multiplier 2.0.

## Data quality and failure behavior
- OHLC bars must be finite and satisfy high >= low, high >= open/close, and low <= open/close.
- Invalid OHLC breaks the contiguous run. Donchian restarts its full lookback; Keltner restarts both EMA and ATR warm-up.
- Warm-up values remain unavailable; no zero filling.
- All output series remain timestamp-aligned and are returned as one three-output indicator instance.
- Invalid parameters and non-chronological timestamps return explicit statuses.

## Integration
- Registered two PriceChannel definitions; total catalog is now 16 indicators.
- Dispatcher routes PriceChannel to MarketPriceChannelIndicators.
- Existing price-pane multi-series adapter renders all three channel outputs together.
- Added a dedicated Qt test target and selector-catalog assertions.

## Verification policy
Tests are authored and registered. No local/X230 tests were run before Batch 6. GitHub Actions may run automatically and must be checked against the exact PR head SHA.

## Exclusions
Ichimoku, Parabolic SAR, Supertrend, ADX/DMI, Stochastic, VWAP, and other indicator families remain out of this slice. This does not claim 50+ indicator parity. No Fincept source, assets, branding, or proprietary materials were copied.
