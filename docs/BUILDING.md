# Building Open Quant Terminal

## Requirements

- CMake 3.27 or newer
- A C++20-capable compiler
- Qt 6.8.x with the Qt Widgets, Network and SQL modules
- Qt Test module when building tests
- Ninja is recommended but not required

CI currently verifies Linux with Qt 6.8.3. Other operating systems and Qt patch versions have not yet been verified.

## Configure

~~~~bash
cmake -S . -B build -DCMAKE_PREFIX_PATH="/path/to/Qt/6.8.x"
~~~~

If Qt is already discoverable through the environment or system package manager, `CMAKE_PREFIX_PATH` can be omitted.

## Build

~~~~bash
cmake --build build --parallel 2
~~~~

Use a low parallelism value on memory-constrained machines.

## Build and run tests

~~~~bash
cmake -S . -B build -DOQT_BUILD_TESTS=ON -DCMAKE_PREFIX_PATH="/path/to/Qt/6.8.x"
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
~~~~

Qt UI tests use the offscreen platform in CI and do not require a display server. Provider client tests use local mock HTTP servers; persistence/integration tests use temporary SQLite databases. Ordinary CI does not require live provider credentials or network access.

## Current application workflows

The Qt desktop shell exposes three navigable research areas:

- **Market Explorer:** select a locally stored instrument/interval, query bounded OHLCV pages, inspect a candlestick/volume chart and table, apply typed filters/sorts, export CSV, and refresh/cancel when the configured provider is available.
- **Economic Data Explorer:** select a locally stored dataset, query bounded observation pages, inspect a time-series chart and table, apply typed filters/sorts, export CSV, and refresh/cancel when the configured provider is available.
- **Macro Calendar:** inspect persisted macro events using effective revisions, an as-of cutoff, date/provider/geography/event-type/status filters and bounded paging. This workflow is read-only and does not call a live macro-event provider.

Market and Economic data use separate SQLite databases. The composition root owns providers, refresh services and stores; UI widgets consume application query/read models and the refresh-task interface rather than calling providers or SQLite directly. Both explorers display source attribution, retrieval time and data-quality status when supplied by the canonical record. Missing values remain missing rather than being coerced to zero.

The Market and Economic catalog selectors currently enumerate locally persisted instrument/dataset records and support pagination. User-facing catalog search and provider capability/coverage presentation are follow-up Batch 4 work; the current selectors do not imply remote provider discovery.

## Shared chart component

Market candles and economic observations are rendered by the reusable `oqt::app::ResearchChartWidget`. It is a presentation component only: it accepts canonical data vectors, performs no storage/provider/network access, and can be embedded by future research views or dashboard tiles. Its data-state contract is covered by `tst_research_chart_widget`.

## Scope and verification boundaries

- No live trading, order submission, custody or broker-account workflow is included.
- No background market polling is implied by the refresh controls.
- Provider access, attribution, terms, rate limits and redistribution rights must be checked before adding new external data sources.
- The full-feature baseline is developed first. X230 performance profiling and Lite Edition resource tuning are deferred until the release-candidate stage after Batch 6.
