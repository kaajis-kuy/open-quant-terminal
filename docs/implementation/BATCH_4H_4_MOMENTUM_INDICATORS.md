# Batch 4H-4A — Momentum Indicator Calculation Foundation

Date: 2026-11-30  
Branch: `feature/batch-4h-moving-average-overlays`

## Scope

This slice adds the first momentum indicator calculation services behind the generic indicator contracts. It does not yet expose RSI/MACD in the Market Explorer UI and does not render independent oscillator panes.

## Registry additions

- RSI: default period 14, accepted period 2..500, oscillator pane, fixed 0..100 scale, one output.
- MACD: defaults fast 12, slow 26, signal 9; each parameter is bounded 1/2..500 as appropriate, oscillator pane, three outputs (MACD, signal, histogram).

## Formula conventions

- RSI uses Wilder's initial arithmetic average of gains/losses, then Wilder smoothing. The first output is available after a complete period of price changes.
- RSI handles a flat window as 50, gains without losses as 100, and losses without gains as 0.
- MACD is EMA(fast) minus EMA(slow); the signal is an EMA of the MACD series; histogram is MACD minus signal.
- EMA uses an SMA seed over the first complete contiguous window. Missing/non-finite closes break the contiguous run; no zero-fill or forward-fill.
- All output series preserve exact input timestamp alignment and represent warm-up/unavailable values with empty optionals.

## Tests authored (not executed)

- RSI known-answer fixture for a strictly rising sequence and warm-up boundary.
- MACD three-output cardinality and exact timestamp alignment.
- Invalid MACD fast/slow parameter ordering.
- Runtime/build/CTest execution remains intentionally deferred until after Batch 6 per maintainer agreement.

## Current limitations

- The new calculation service is not yet connected to the UI.
- The generic chart widget currently renders price-pane line overlays only; no separate RSI/MACD oscillator pane or histogram rendering is claimed.
- MACD/RSI source tests are authored only; no compile or runtime pass is claimed.
- The 50+ named indicator target remains a roadmap target, not current parity.

## Next

Add registry-driven catalog selection and parameter editing, connect existing trend and momentum calculation services to Market Explorer, then implement independent oscillator pane layout/scale and multi-style rendering.

## Automatic CI observation and correction

- Automatic push workflow #914 completed Configure and Build successfully, then CTest reported 42/43 passing.
- The sole failure was the older trend-registry test still asserting a count of 5 after RSI and MACD were registered. The new RSI/MACD calculation test passed.
- Corrected `tst_market_trend_indicators` to expect seven definitions and explicitly assert RSI/MACD registry membership.
- Fix commit: `754a78206feb0109c82598c5c72d4c142c24eb1e`.
- Follow-up automatic workflow #915 is queued at the time of this update. No result is claimed yet.
- These Actions runs were automatically triggered by pushes; no manual X230 test or deliberate test run was initiated.
