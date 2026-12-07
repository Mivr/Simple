# tools/lake/parquet

`lake.sh <lakeprint binary> <raw file> <lake directory>` adds to the lake the rows of the raw file that it does not hold
yet (`plan/wave5/port.md` section 8). `lake.sql` is the one SQL file; the script runs it with a pinned DuckDB
(`duckdb==2.0.1`) through `uv run --offline`, so nothing is downloaded: the package must already be in the uv cache.
`UV_CACHE_DIR` defaults to `/data/simple-cache/lake/uv`; `LAKE_UV` names the `uv` binary (default `uv`).

## Layout

```
<lake>/marks
<lake>/<system>/<kind>/<yyyy-mm-dd UTC>/part-<first seq>-<last seq>.parquet
```

System and kind are numbers. Each row goes to the day of its own `time_us` (floor division, so a negative time falls
on its day before 1970); rows of unknown time (`INT64_MIN`) go to the day `unknown`. One file per system, kind and day
of a batch, its rows in `seq` order, named by the lowest and highest `seq` in it. Columns: `system` USMALLINT, `kind`
USMALLINT, `seq` UBIGINT, `cause` UBIGINT, `time_us` BIGINT, `received` BOOLEAN, `origin_system` USMALLINT,
`origin_seq` UBIGINT, `payload` BLOB (empty, not null, for an empty payload).

## One run

1. A new lake (missing or empty directory) gets an empty marks file. A lake that holds files but no marks is refused.
2. Recovery: a `.batch` with a `ready` file is finished (step 5); a `.batch` without one is thrown away.
3. `lakeprint` prints into `.batch/printed`; lines starting with a digit are rows, the rest are the new marks. Any
   exit code but 0 throws the batch away and stops the run (code 3), the lake unchanged.
4. DuckDB writes the Parquet files under `.batch/out` (the temporary names) and syncs them; then `.batch/ready`.
5. Every file is renamed into its place in the lake, and only then the marks file is replaced; `.batch` is removed.

A crash before `ready` repeats the batch: the marks are unchanged, so the same rows print again under the same names.
After `ready` the next run finishes the renames and the marks, so nothing is lost or written twice.

## Tests

`tests/test_lake.py`, run by hand from the repository root with the built tools:

```
LAKEPRINT=<lakeprint> LAKEGEN=<lakegen> LAKE_UV=<uv> UV_CACHE_DIR=<cache under /data> LAKE_TEST_TMP=<dir under /data> \
  python3 -I -B -m unittest discover -s tools/lake/parquet/tests
```

`lakegen` is `//tools/lake/print:lakegen`. Without the variables the tests skip.

- `test_duckdb_reads_every_column_back`: every printed row comes back with every column, its type, and its place.
- `test_a_rerun_after_a_crash_gives_each_row_once`: the script is killed at each call of `uv`, `mv` and `sync` in turn,
  run again, then run once more after the raw file grows; each time the lake equals that of a run with no crash.
