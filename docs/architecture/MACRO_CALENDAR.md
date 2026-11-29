# Batch 3E — Macro Calendar Application Workflow

## Read path

Qt Macro Calendar UI → application MacroCalendarQuery → AppCompositionRoot → SqliteMacroEventStore → existing Economic SQLite (schema v3).

The UI is read-only and depends only on the application query. It does not access SQLite stores or provider clients.

## Effective revision semantics

- Stable event identity is (provider_id, event_id); revision identity is revision_id.
- A calendar query ranks revisions per stable event identity and returns one effective revision.
- An optional as-of timestamp excludes revisions published after that instant. The latest remaining revision wins; ties resolve by revision_id descending.
- The effective revision is selected before scheduled-time/geography/event-type/status filters and pagination. This prevents older revisions from resurfacing when a later revision changes a field.
- Results are ordered by scheduled UTC timestamp, provider ID and event ID before bounded paging.

## Timezone and missing data

- Storage keeps scheduled and actual release timestamps as UTC instants and retains the explicit IANA timezone ID.
- UI renders the scheduled instant in the event's IANA timezone and labels the zone. It does not infer timezone from the machine.
- Missing actual/previous/forecast values display as an em dash; they are never converted to zero.

## Provider policy

Batch 3E does not add a live event provider, network calls, credentials or sample data. The calendar displays persisted canonical events only. Any provider requires a separate review of terms, attribution, authentication, rate limits and redistribution rights.

## Verification

Unit tests cover malformed/reversed bounds, invalid filters/status, invalid page size/offset/as-of timestamps, loader absence and argument normalization. SQLite integration tests cover effective-revision collapse, post-selection filters, as-of cutoff, equal-timestamp revision tie-break, provider/event ordering, stable page boundaries and preservation of missing values. Composition-root tests exercise persistence → application query using temporary SQLite and verify the Market module remains available when Economic storage fails. Qt UI tests cover initial unavailable state, populated events, timezone display, missing numeric rendering, read-only behavior, provider/geography/event-type/status filters, date-range validation, next/previous navigation, empty results and query errors. CI uses temporary databases and deterministic fixtures only.
