# Batch 4H — Market Moving-Average Overlays Implementation

## Status

Implementation slice committed on `feature/batch-4h-moving-average-overlays`, based on the approved Batch 4H audit branch `planning/batch-4h-market-indicators-audit`.

- Audit baseline: `4c774d8bbbf65753a49155b8d0b332fbbf66c5a0`
- Scope approval: maintainer approved SMA/EMA-only implementation on 2026-11-30.
- Current implementation status: code and regression tests authored; no build or tests have been executed. Verification remains deferred until after Batch 6 by explicit project policy.

## Implemented

### Calculation module

- Added `src/application/MarketMovingAverages.h` with pure deterministic SMA and EMA calculations over canonical market bars.
- Period validation is bounded to 1..5,000, matching the chart query cap.
- Output contains one point per input bar and preserves the supplied timestamp/order.
- Warm-up values are represented as unavailable optionals, not zeroes.
- A non-finite close breaks the current contiguous calculation run; subsequent values must warm up again.
- SMA uses a rolling window and long-double accumulation to reduce intermediate overflow.
- EMA uses `alpha = 2 / (period + 1)` and is seeded with the SMA of the first complete valid window in each contiguous run.
- No sorting is performed by the calculation module; the application chart query is responsible for ascending timestamp order.

### Chart and UI

- `ResearchChartWidget` accepts and paints moving-average overlays over the existing OHLC candles.
- Overlay values participate in the visible price scale; missing values split the polyline instead of connecting across gaps.
- Market Explorer has independent SMA/EMA enable controls and editable periods (defaults: SMA 20, EMA 50; range 1..5,000).
- Toggling or changing an enabled period reloads the independent chart query and recalculates overlays. Disabling both removes overlays while retaining candles.
- Economic chart behavior remains unchanged.

### Regression coverage authored

- Known-answer SMA and EMA calculations.
- Warm-up boundaries and timestamp alignment.
- EMA SMA-seed convention and recurrence.
- Non-finite input gap/reset behavior.
- Invalid periods and period-one behavior.
- Chart overlay lifecycle and UI enable/disable/period changes.
- CMake target `tst_market_moving_averages` registered.

## Boundaries preserved

- No indicator signals, buy/sell recommendations, strategy execution or order actions.
- No RSI, MACD, Bollinger Bands, ATR, multi-instrument overlays or economic overlays.
- No new provider, live feed, polling, streaming, database migration or third-party dependency.
- Calculation logic remains outside the Qt chart widget.

## Verification policy

The regression tests are authored but have NOT completed verification. A push-triggered GitHub Actions run (#877) was inadvertently started by a documentation commit; Configure passed, Build failed because a UI test used typed `findChild<ResearchChartWidget*>()` on a class without `Q_OBJECT`. This was corrected in commit `664054103c63cd23117505102bb619e9ce3c778f` by finding the object as `QWidget*` before casting. The workflow was not rerun, and CTest was skipped. Avoid deliberate CI reruns or manual X230 testing before Batch 6 is complete. At the agreed post-Batch-6 verification phase, run Configure, Build and the complete CTest suite on the exact implementation PR head; record failures and evidence accurately. No passing result is claimed now.

## Remaining review

- Perform static review of the final diff and documentation.
- Open a separate implementation PR only when the slice is ready for review; keep it Draft/Open/Unmerged pending explicit maintainer acceptance.
- Do not merge without separate explicit authorization.

## Batch 4H-2 continuation

The original SMA/EMA-only slice has since been extended with generic indicator contracts and a price-series adapter. See `docs/implementation/BATCH_4H_2_GENERIC_INDICATOR_CONTRACTS.md` for the complete 4H-2 record. The chart now stores generic timestamped output series internally while preserving the existing SMA/EMA setter as an adapter. Generic price series are validated against the chart's exact chronological timestamp axis.

This does not add new indicator formulas or separate pane rendering. The full 50+ indicator and UI parity target remains outstanding. The new 4H-2 test sources are authored but not intentionally run; the successful automatic workflow #881 ran on earlier documentation commit `1433f9b`, before this code was pushed, so it is not verification evidence for 4H-2.
