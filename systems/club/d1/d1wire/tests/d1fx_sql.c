#include "systems/club/d1/d1wire/tests/d1fx.h"

const char d1fx_sql_resv_changed[] =
    "SELECT * FROM (SELECT strftime('%Y-%m-%dT%H:%M:%f', updated_at) AS k, substr(id, 1, 40) AS id, subst"
    "r(event_id, 1, 40) AS event, substr(table_id, 1, 20) AS tbl, party_size AS party, substr(arrival_tim"
    "e, 1, 8) AS arrival, substr(status, 1, 16) AS status, substr(cancelled_at, 1, 40) AS cancelled, subs"
    "tr(created_at, 1, 40) AS created, substr(updated_at, 1, 40) AS updated, substr(language, 1, 8) AS la"
    "ng, substr(name, 1, 128) AS name, substr(phone, 1, 32) AS phone, substr(email, 1, 128) AS email, sub"
    "str(notes, 1, 1024) AS notes, substr(cancellation_reason, 1, 128) AS reason FROM reservations) WHERE"
    " k > ? OR (k = ? AND id > ?) ORDER BY k, id LIMIT 25";

const char d1fx_sql_resv_all[] =
    "SELECT * FROM (SELECT substr(id, 1, 40) AS id, substr(event_id, 1, 40) AS event, substr(table_id, 1,"
    " 20) AS tbl, party_size AS party, substr(arrival_time, 1, 8) AS arrival, substr(status, 1, 16) AS st"
    "atus, substr(cancelled_at, 1, 40) AS cancelled, substr(created_at, 1, 40) AS created, substr(updated"
    "_at, 1, 40) AS updated, substr(language, 1, 8) AS lang, substr(name, 1, 128) AS name, substr(phone, "
    "1, 32) AS phone, substr(email, 1, 128) AS email, substr(notes, 1, 1024) AS notes, substr(cancellatio"
    "n_reason, 1, 128) AS reason FROM reservations) WHERE id > ? ORDER BY id LIMIT 25";

const char d1fx_sql_missing[] =
    "SELECT substr(value, 1, 40) AS id FROM json_each(?) WHERE value NOT IN (SELECT id FROM reservations)";

const char d1fx_sql_check[] =
    "SELECT * FROM (SELECT substr(id, 1, 40) AS id, substr(event_id, 1, 40) AS event, substr(table_id, 1,"
    " 20) AS tbl, party_size AS party, substr(arrival_time, 1, 8) AS arrival, substr(status, 1, 16) AS st"
    "atus, substr(cancelled_at, 1, 40) AS cancelled, substr(created_at, 1, 40) AS created, substr(updated"
    "_at, 1, 40) AS updated, substr(language, 1, 8) AS lang, substr(name, 1, 128) AS name, substr(phone, "
    "1, 32) AS phone, substr(email, 1, 128) AS email, substr(notes, 1, 1024) AS notes, substr(cancellatio"
    "n_reason, 1, 128) AS reason FROM reservations) WHERE id = ?";

const char d1fx_sql_series[] =
    "SELECT * FROM (SELECT substr(id, 1, 40) AS id, substr(name, 1, 120) AS name FROM event_series) WHERE"
    " id > ? ORDER BY id LIMIT 200";

const char d1fx_sql_update[] =
    "UPDATE reservations SET table_id = CASE WHEN ? THEN ? ELSE table_id END, party_size = CASE WHEN ? TH"
    "EN ? ELSE party_size END, arrival_time = CASE WHEN ? THEN ? ELSE arrival_time END, notes = CASE WHEN"
    " ? THEN ? ELSE notes END, updated_at = strftime('%Y-%m-%dT%H:%M:%SZ', 'now') WHERE id = ? AND status"
    " = 'active'";

const char d1fx_sql_cancel[] =
    "UPDATE reservations SET status = 'cancelled', cancelled_at = ?, cancellation_reason = ?, updated_at "
    "= strftime('%Y-%m-%dT%H:%M:%SZ', 'now') WHERE id = ? AND status = 'active'";

const char d1fx_sql_reinstate[] =
    "UPDATE reservations SET status = 'active', cancelled_at = NULL, cancellation_reason = NULL, updated_"
    "at = strftime('%Y-%m-%dT%H:%M:%SZ', 'now') WHERE id = ? AND status = 'cancelled'";

const char d1fx_sql_book[] =
    "INSERT INTO reservations (id, event_id, table_id, party_size, arrival_time, name, phone, email, norm"
    "alized_email, opt_in, manage_token, status, language, notes, published_to_telegram, published_at, co"
    "nfirmation_email_sent) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, 0, ?, 'active', ?, ?, 1, strftime('%Y-%m-%"
    "dT%H:%M:%SZ', 'now'), 1)";

const char d1fx_sql_events[] =
    "WITH p AS (SELECT substr(id, 1, 40) AS id, start_datetime, end_datetime, brand_id, status, name, CAS"
    "E WHEN json_valid(data) THEN data END AS d FROM event) SELECT p.id AS id, substr(p.start_datetime, 1"
    ", 40) AS starts, substr(p.end_datetime, 1, 40) AS ends, substr(p.brand_id, 1, 40) AS brand, substr(p"
    ".status, 1, 16) AS status, substr(p.name, 1, 120) AS name, substr(json_extract(p.d, '$.series_id'), "
    "1, 40) AS series, (SELECT group_concat(substr(x.value, 1, 40), ',') FROM (SELECT value FROM json_eac"
    "h(p.d, '$.extra_brand_ids') LIMIT 9) AS x) AS extra, json_extract(p.d, '$.sold_out') AS sold_out, su"
    "bstr(json_extract(CASE WHEN json_valid(s.data) THEN s.data END, '$.event_type[0]'), 1, 16) AS kind F"
    "ROM p LEFT JOIN event_series AS s ON s.id = json_extract(p.d, '$.series_id') WHERE p.id > ? ORDER BY"
    " p.id LIMIT 50";
