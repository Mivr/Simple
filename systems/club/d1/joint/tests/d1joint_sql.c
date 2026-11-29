#include <string.h>

#include "systems/club/d1/joint/tests/d1joint.h"

static const char k_changed[] =
    "SELECT * FROM (SELECT strftime('%Y-%m-%dT%H:%M:%f', updated_at) AS k, substr(id, 1, 40) AS id, "
    "substr(event_id, 1, 40) AS event, substr(table_id, 1, 20) AS tbl, party_size AS party, "
    "substr(arrival_time, 1, 8) AS arrival, substr(status, 1, 16) AS status, substr(cancelled_at, 1, 40) AS "
    "cancelled, substr(created_at, 1, 40) AS created, substr(updated_at, 1, 40) AS updated, substr(language, 1, 8) "
    "AS lang, substr(name, 1, 128) AS name, substr(phone, 1, 32) AS phone, substr(email, 1, 128) AS email, "
    "substr(notes, 1, 1024) AS notes, substr(cancellation_reason, 1, 128) AS reason FROM reservations) WHERE k > ? "
    "OR (k = ? AND id > ?) ORDER BY k, id LIMIT 25";

static const char k_all[] =
    "SELECT * FROM (SELECT substr(id, 1, 40) AS id, substr(event_id, 1, 40) AS event, substr(table_id, 1, 20) AS "
    "tbl, party_size AS party, substr(arrival_time, 1, 8) AS arrival, substr(status, 1, 16) AS status, "
    "substr(cancelled_at, 1, 40) AS cancelled, substr(created_at, 1, 40) AS created, substr(updated_at, 1, 40) AS "
    "updated, substr(language, 1, 8) AS lang, substr(name, 1, 128) AS name, substr(phone, 1, 32) AS phone, "
    "substr(email, 1, 128) AS email, substr(notes, 1, 1024) AS notes, substr(cancellation_reason, 1, 128) AS reason "
    "FROM reservations) WHERE id > ? ORDER BY id LIMIT 25";

static const char k_check[] =
    "SELECT * FROM (SELECT substr(id, 1, 40) AS id, substr(event_id, 1, 40) AS event, substr(table_id, 1, 20) AS "
    "tbl, party_size AS party, substr(arrival_time, 1, 8) AS arrival, substr(status, 1, 16) AS status, "
    "substr(cancelled_at, 1, 40) AS cancelled, substr(created_at, 1, 40) AS created, substr(updated_at, 1, 40) AS "
    "updated, substr(language, 1, 8) AS lang, substr(name, 1, 128) AS name, substr(phone, 1, 32) AS phone, "
    "substr(email, 1, 128) AS email, substr(notes, 1, 1024) AS notes, substr(cancellation_reason, 1, 128) AS reason "
    "FROM reservations) WHERE id = ?";

static const char k_missing[] =
    "SELECT substr(value, 1, 40) AS id FROM json_each(?) WHERE value NOT IN (SELECT id FROM reservations)";

static const char k_series[] =
    "SELECT * FROM (SELECT substr(id, 1, 40) AS id, substr(name, 1, 120) AS name FROM "
    "event_series) WHERE id > ? ORDER BY id LIMIT 200";

static const char k_events[] =
    "WITH p AS (SELECT substr(id, 1, 40) AS id, start_datetime, end_datetime, brand_id, status, name, CASE WHEN "
    "json_valid(data) THEN data END AS d FROM event) SELECT p.id AS id, substr(p.start_datetime, 1, 40) AS starts, "
    "substr(p.end_datetime, 1, 40) AS ends, substr(p.brand_id, 1, 40) AS brand, substr(p.status, 1, 16) AS status, "
    "substr(p.name, 1, 120) AS name, substr(json_extract(p.d, '$.series_id'), 1, 40) AS series, (SELECT "
    "group_concat(substr(x.value, 1, 40), ',') FROM (SELECT value FROM json_each(p.d, '$.extra_brand_ids') LIMIT 9) "
    "AS x) AS extra, json_extract(p.d, '$.sold_out') AS sold_out, substr(json_extract(CASE WHEN json_valid(s.data) "
    "THEN s.data END, '$.event_type[0]'), 1, 16) AS kind FROM p LEFT JOIN event_series AS s ON s.id = "
    "json_extract(p.d, '$.series_id') WHERE p.id > ? ORDER BY p.id LIMIT 50";

static const char k_update[] =
    "UPDATE reservations SET table_id = CASE WHEN ? THEN ? ELSE table_id END, party_size = CASE WHEN ? THEN ? ELSE "
    "party_size END, arrival_time = CASE WHEN ? THEN ? ELSE arrival_time END, notes = CASE WHEN ? THEN ? ELSE notes "
    "END, updated_at = strftime('%Y-%m-%dT%H:%M:%SZ', 'now') WHERE id = ? AND status = 'active'";

static const char k_cancel[] =
    "UPDATE reservations SET status = 'cancelled', cancelled_at = ?, cancellation_reason = ?, updated_at = "
    "strftime('%Y-%m-%dT%H:%M:%SZ', 'now') WHERE id = ? AND status = 'active'";

static const char k_reinstate[] =
    "UPDATE reservations SET status = 'active', cancelled_at = NULL, cancellation_reason = NULL, updated_at = "
    "strftime('%Y-%m-%dT%H:%M:%SZ', 'now') WHERE id = ? AND status = 'cancelled'";

static const char k_book[] =
    "INSERT INTO reservations (id, event_id, table_id, party_size, arrival_time, name, phone, email, "
    "normalized_email, opt_in, manage_token, status, language, notes, published_to_telegram, published_at, "
    "confirmation_email_sent) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, 0, ?, 'active', ?, ?, 1, "
    "strftime('%Y-%m-%dT%H:%M:%SZ', 'now'), 1)";

static const char *const k_statements[DJ_SQL_COUNT] = {
    "", k_changed, k_all, k_missing, k_events, k_series, k_check, k_update, k_cancel, k_reinstate, k_book,
};

core_str_t dj_sql_text(dj_sql_t sql) {
    if (sql <= DJ_SQL_UNKNOWN || sql >= DJ_SQL_COUNT) return (core_str_t){NULL, 0};
    return core_str_from_cstr(k_statements[sql]);
}

dj_sql_t dj_sql_of(core_str_t text) {
    for (int sql = DJ_SQL_CHANGED; sql < DJ_SQL_COUNT; sql++) {
        if (core_str_eq(text, dj_sql_text((dj_sql_t)sql))) return (dj_sql_t)sql;
    }
    return DJ_SQL_UNKNOWN;
}
