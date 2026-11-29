# Batch 3C — BLS Public Data API v1

## Initial scope
- Provider ID: `bls`
- Curated series: `LNS14000000` — U.S. unemployment rate, seasonally adjusted.
- Canonical dataset ID: `bls.LNS14000000`
- Transport: POST JSON to the official BLS Public Data API v1 endpoint.
- Authentication: none; API v1 does not require registration or an API key.
- Dataset discovery: unsupported in API v1; only curated series identifiers are accepted.
- Vintage/as-of queries: unsupported. Retrieval timestamp is provenance, not a vintage.

## Normalization
- Monthly periods `M01`–`M12` map to the first calendar day of each month.
- Annual-average period `M13` is not coerced into January; it is skipped with a partial-quality warning.
- Missing values are retained as null observations and counted in quality metadata.
- Footnotes are retained as quality warnings.
- Date range, ordering, and row limit are applied locally after the year-bounded API response.
- Canonical metadata: percent, monthly, US, seasonally adjusted, unemployment rate.
- BLS and FRED unemployment series may share the same underlying Current Population Survey source lineage. A comparison must not characterize them as independent measurements or infer equivalence from labels alone.

## API limits and terms
- API v1 limits: 25 queries/day, 25 series/query, 10 years/query, 50 requests/10 seconds.
- The adapter requests one series per call, enforces a persisted local rolling 24-hour budget of 25 calls, and does not retry HTTP failures or 429 responses.
- BLS asks users to cite the retrieval date and include this exact disclaimer: “BLS.gov cannot vouch for the data or analyses derived from these data after the data have been retrieved from BLS.gov.” Do not use the BLS logo or imply endorsement.
- BLS published materials are generally public domain, subject to the stated exceptions and third-party source terms. This curated BLS series is sourced directly from BLS.

## Official references
- https://www.bls.gov/developers/
- https://www.bls.gov/developers/api_faqs.htm
- https://www.bls.gov/developers/api_signature.htm
- https://www.bls.gov/developers/termsOfService.htm
- https://www.bls.gov/opub/copyright-information.htm

## Test policy
All adapter and provider tests use deterministic fixtures or preflight validation. CI must not call the live BLS API. No manual X230 verification is required during development; integrated device verification remains deferred until the release-candidate stage.
