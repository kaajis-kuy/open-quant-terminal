# Batch 4G — Shared Chart Controls & Time-Range Queries

## Status

Implementation in progress on `feature/batch-4g-chart-time-range`, based on accepted Batch 4F HEAD `99e35cfd51bcedaf0cfe9928c3eecc560c82bc79`.

The maintainer approved the audit recommendation on 2026-11-30. This document records implementation intent and code changes; it does not claim build or test verification.

## Implemented in this slice

- Added independent chart date controls to Market Explorer and Economic Data Explorer.
- Market chart queries use a UTC half-open range: start inclusive, day after selected end exclusive.
- Economic chart queries use an inclusive observation-period range.
- Chart queries always request offset 0 and at most 5,000 rows, independently of table page size/offset.
- Chart results are explicitly sorted ascending by timestamp or period; table pagination and table sorting no longer determine chart contents.
- Chart status displays Empty, Partial, Truncated, OK, or Unavailable, together with returned coverage, retrieval time, and source attribution when available.
- Chart queries remain behind existing application query interfaces. UI does not access SQLite stores or providers.
- Static review correction: a failed table-page query no longer clears the independently loaded chart; chart state is now changed only by the chart query/range workflow.
- No schema migration, new dependency, provider, network polling, streaming, FX, trading, or wallet mutation was added.

## Query semantics

| Domain | Start boundary | End boundary | Sort | Bound |
| --- | --- | --- | --- | --- |
| Market | Timestamp >= 00:00 UTC on start date | Timestamp < 00:00 UTC on day after end date | Timestamp ascending | 5,000 bars |
| Economic | Period >= start date | Period <= end date | Period ascending | 5,000 observations |

The chart range is independent of table filters, table sort, and table pagination. Users apply chart ranges through the chart-specific controls.

## Testing policy

Per maintainer decision, implementation work proceeds through Batch 6 before the planned testing phase. Regression tests capture query separation, exact UTC/date boundary values, ascending order, and independent table pagination. No local X230 test run or manual test is requested before Batch 6 is complete. Do not record the implementation as verified until the agreed testing phase is performed and evidence is attached.

## Remaining work

- Review the implementation diff and test coverage.
- Complete any follow-up corrections identified during code review.
- Open a separate implementation PR when the implementation slice is ready for review; keep it Draft/Open/Unmerged until explicitly accepted.
- After Batch 6, run the agreed verification plan and record exact environment, commit, build, and test evidence.
