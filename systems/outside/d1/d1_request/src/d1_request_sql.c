#include "systems/outside/d1/d1_request/src/d1_request_rules.h"

static const char resv_changed_sql[] =
    "SELECT * FROM (SELECT strftime('%Y-%m-%dT%H:%M:%f', updated_at) AS k, "
    "substr(id, 1, 40) AS id, substr(event_id, 1, 40) AS event, substr(table_id, 1, 20) AS tbl, "
    "party_size AS party, substr(arrival_time, 1, 8) AS arrival, substr(status, 1, 16) AS status, "
    "substr(cancelled_at, 1, 40) AS cancelled, substr(created_at, 1, 40) AS created, "
    "substr(updated_at, 1, 40) AS updated, substr(language, 1, 8) AS lang, substr(name, 1, 128) AS name, "
    "substr(phone, 1, 32) AS phone, substr(email, 1, 128) AS email, substr(notes, 1, 1024) AS notes, "
    "substr(cancellation_reason, 1, 128) AS reason"
    " FROM reservations) WHERE k > ? OR (k = ? AND id > ?) ORDER BY k, id LIMIT 25";

static const char resv_all_sql[] =
    "SELECT * FROM (SELECT "
    "substr(id, 1, 40) AS id, substr(event_id, 1, 40) AS event, substr(table_id, 1, 20) AS tbl, "
    "party_size AS party, substr(arrival_time, 1, 8) AS arrival, substr(status, 1, 16) AS status, "
    "substr(cancelled_at, 1, 40) AS cancelled, substr(created_at, 1, 40) AS created, "
    "substr(updated_at, 1, 40) AS updated, substr(language, 1, 8) AS lang, substr(name, 1, 128) AS name, "
    "substr(phone, 1, 32) AS phone, substr(email, 1, 128) AS email, substr(notes, 1, 1024) AS notes, "
    "substr(cancellation_reason, 1, 128) AS reason"
    " FROM reservations) WHERE id > ? ORDER BY id LIMIT 25";

static const char check_sql[] =
    "SELECT * FROM (SELECT "
    "substr(id, 1, 40) AS id, substr(event_id, 1, 40) AS event, substr(table_id, 1, 20) AS tbl, "
    "party_size AS party, substr(arrival_time, 1, 8) AS arrival, substr(status, 1, 16) AS status, "
    "substr(cancelled_at, 1, 40) AS cancelled, substr(created_at, 1, 40) AS created, "
    "substr(updated_at, 1, 40) AS updated, substr(language, 1, 8) AS lang, substr(name, 1, 128) AS name, "
    "substr(phone, 1, 32) AS phone, substr(email, 1, 128) AS email, substr(notes, 1, 1024) AS notes, "
    "substr(cancellation_reason, 1, 128) AS reason"
    " FROM reservations) WHERE id = ?";

static const char missing_sql[] =
    "SELECT substr(value, 1, 40) AS id FROM json_each(?) WHERE value NOT IN (SELECT id FROM reservations)";

static const char series_sql[] =
    "SELECT * FROM (SELECT substr(id, 1, 40) AS id, substr(name, 1, 120) AS name FROM event_series) "
    "WHERE id > ? ORDER BY id LIMIT 200";

static const char events_sql[] =
    "WITH p AS (SELECT substr(id, 1, 40) AS id, start_datetime, end_datetime, brand_id, status, name, "
    "CASE WHEN json_valid(data) THEN data END AS d FROM event) "
    "SELECT p.id AS id, substr(p.start_datetime, 1, 40) AS starts, substr(p.end_datetime, 1, 40) AS ends, "
    "substr(p.brand_id, 1, 40) AS brand, substr(p.status, 1, 16) AS status, substr(p.name, 1, 120) AS name, "
    "substr(json_extract(p.d, '$.series_id'), 1, 40) AS series, "
    "(SELECT group_concat(substr(x.value, 1, 40), ',') FROM "
    "(SELECT value FROM json_each(p.d, '$.extra_brand_ids') LIMIT 9) AS x) AS extra, "
    "json_extract(p.d, '$.sold_out') AS sold_out, "
    "substr(json_extract(CASE WHEN json_valid(s.data) THEN s.data END, '$.event_type[0]'), 1, 16) AS kind "
    "FROM p LEFT JOIN event_series AS s ON s.id = json_extract(p.d, '$.series_id') "
    "WHERE p.id > ? ORDER BY p.id LIMIT 50";

static const char update_sql[] =
    "UPDATE reservations SET table_id = CASE WHEN ? THEN ? ELSE table_id END, "
    "party_size = CASE WHEN ? THEN ? ELSE party_size END, "
    "arrival_time = CASE WHEN ? THEN ? ELSE arrival_time END, notes = CASE WHEN ? THEN ? ELSE notes END, "
    "updated_at = strftime('%Y-%m-%dT%H:%M:%SZ', 'now') WHERE id = ? AND status = 'active'";

static const char cancel_sql[] =
    "UPDATE reservations SET status = 'cancelled', cancelled_at = ?, cancellation_reason = ?, "
    "updated_at = strftime('%Y-%m-%dT%H:%M:%SZ', 'now') WHERE id = ? AND status = 'active'";

static const char reinstate_sql[] =
    "UPDATE reservations SET status = 'active', cancelled_at = NULL, cancellation_reason = NULL, "
    "updated_at = strftime('%Y-%m-%dT%H:%M:%SZ', 'now') WHERE id = ? AND status = 'cancelled'";

static const char book_sql[] =
    "INSERT INTO reservations (id, event_id, table_id, party_size, arrival_time, name, phone, email, "
    "normalized_email, opt_in, manage_token, status, language, notes, published_to_telegram, published_at, "
    "confirmation_email_sent) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, 0, ?, 'active', ?, ?, 1, "
    "strftime('%Y-%m-%dT%H:%M:%SZ', 'now'), 1)";

static core_str_t view(const char *text, size_t bytes) { return (core_str_t){text, bytes - 1}; }

static core_str_t push_statement(uint8_t kind) {
    switch (kind) {
    case RESERVATIONS_KIND_UPDATE: return view(update_sql, sizeof update_sql);
    case RESERVATIONS_KIND_CANCEL: return view(cancel_sql, sizeof cancel_sql);
    case RESERVATIONS_KIND_REINSTATE: return view(reinstate_sql, sizeof reinstate_sql);
    case RESERVATIONS_KIND_BOOK: return view(book_sql, sizeof book_sql);
    default: return (core_str_t){NULL, 0};
    }
}

core_str_t d1_request_statement(uint16_t operation, uint8_t kind) {
    switch (operation) {
    case D1_OP_RESV_CHANGED: return view(resv_changed_sql, sizeof resv_changed_sql);
    case D1_OP_RESV_ALL: return view(resv_all_sql, sizeof resv_all_sql);
    case D1_OP_RESV_MISSING: return view(missing_sql, sizeof missing_sql);
    case D1_OP_EVENTS: return view(events_sql, sizeof events_sql);
    case D1_OP_SERIES: return view(series_sql, sizeof series_sql);
    case D1_OP_CHECK: return view(check_sql, sizeof check_sql);
    case D1_OP_PUSH: return push_statement(kind);
    default: return (core_str_t){NULL, 0};
    }
}
