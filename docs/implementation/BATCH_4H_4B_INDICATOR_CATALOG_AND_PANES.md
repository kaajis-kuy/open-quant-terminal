# Batch 4H-4B — Indicator Catalog UI and Multi-Pane Chart Integration

Date: 2026-11-30  
Branch: `feature/batch-4h-moving-average-overlays`

## Delivered source changes

- Added `MarketTechnicalIndicators` as a registry-driven dispatcher for the currently implemented Trend and Momentum calculation services.
- Added `TechnicalIndicatorPanel` with registry-populated indicator selection, parameter editors generated from parameter definitions, multiple indicator instances, enable/disable controls and removal.
- Integrated the catalog into Market Explorer. Existing SMA/EMA controls remain available for compatibility and are routed through the same dispatcher.
- Added separate oscillator chart panes with independent per-pane scales. RSI uses its declared fixed 0–100 range; MACD uses an independent range that includes zero.
- Added MACD histogram bar rendering; MACD and signal lines render in the same pane.
- Chart pane and price-series setters validate exact timestamp alignment before replacing existing series. Economic chart behavior remains separate.

## Current supported registry

Seven definitions are currently registered: SMA, EMA, WMA, HMA, VWMA, RSI and MACD. The first five render in the price pane; RSI and MACD render in separate oscillator panes. This is an initial functional catalog, not 50+ feature parity.

## Tests authored (not executed intentionally)

- `tst_technical_indicator_panel`: registry selection, generated RSI/MACD parameter controls, adding instances, enabled state, notifications and removal.
- `tst_market_technical_indicators`: trend/momentum dispatch, multi-output MACD, disabled-instance omission and unknown indicator status.
- `tst_research_chart_widget`: oscillator pane alignment, invalid pane rejection, atomic retention and clearing.
- Existing market moving-average and momentum tests remain registered.

## Known limitations

- Active instance parameters are configured when adding an indicator; editing an already-added instance in place is not yet supported.
- Current chart rendering styles implemented in this slice are line and histogram. Other declared styles (area, step line and points) remain future work.
- Indicator panes use a simple stacked layout; advanced pane resizing, drag ordering, axis controls and crosshair synchronization remain future work.
- Registry still contains seven named definitions; catalog expansion toward 50+ remains planned.
- No runtime/build/CTest pass is claimed for this slice. Runtime verification policy remains deferred until after Batch 6. GitHub Actions may run automatically on pushes; such automatic runs are reported separately.

## Next

Add in-place parameter editing, chart pane ordering/visibility and stronger UI integration tests; then expand indicator families (volatility, volume, channels and additional momentum/trend formulas) with deterministic fixtures.
