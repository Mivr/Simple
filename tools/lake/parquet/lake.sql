CREATE TABLE printed AS
SELECT *
FROM read_csv(
    getvariable('rows_path'),
    delim = '\t',
    header = false,
    quote = '',
    escape = '',
    auto_detect = false,
    columns = {
        'system': 'VARCHAR',
        'kind': 'VARCHAR',
        'seq': 'VARCHAR',
        'cause': 'VARCHAR',
        'time_us': 'VARCHAR',
        'received': 'VARCHAR',
        'origin_system': 'VARCHAR',
        'origin_seq': 'VARCHAR',
        'payload': 'VARCHAR'
    }
);

CREATE TABLE lake_rows AS
SELECT
    CAST(system AS USMALLINT) AS system,
    CAST(kind AS USMALLINT) AS kind,
    CAST(seq AS UBIGINT) AS seq,
    CAST(cause AS UBIGINT) AS cause,
    CAST(time_us AS BIGINT) AS time_us,
    CAST(CAST(received AS UTINYINT) AS BOOLEAN) AS received,
    CAST(origin_system AS USMALLINT) AS origin_system,
    CAST(origin_seq AS UBIGINT) AS origin_seq,
    unhex(coalesce(payload, '')) AS payload
FROM printed;

CREATE TABLE lake_days AS
SELECT
    *,
    CASE
        WHEN time_us = -9223372036854775808 THEN 'unknown'
        ELSE strftime(
            DATE '1970-01-01'
            + CAST(time_us // 86400000000 - CASE WHEN time_us % 86400000000 < 0 THEN 1 ELSE 0 END AS INTEGER),
            '%Y-%m-%d'
        )
    END AS day
FROM lake_rows;

CREATE VIEW lake_parts AS
SELECT system, kind, day, min(seq) AS first_seq, max(seq) AS last_seq, count(*) AS row_count
FROM lake_days
GROUP BY system, kind, day
ORDER BY system, kind, day;

CREATE MACRO lake_part() AS TABLE
SELECT system, kind, seq, cause, time_us, received, origin_system, origin_seq, payload
FROM lake_days
WHERE system = getvariable('part_system') AND kind = getvariable('part_kind') AND day = getvariable('part_day')
ORDER BY seq;
