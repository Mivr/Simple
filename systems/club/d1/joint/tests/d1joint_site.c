#include <string.h>

#include "systems/club/d1/joint/tests/d1joint.h"

enum { DOM_BYTES = 262144, CONSTRAINT_CODE = 7500, AUTH_CODE = 10000 };

static _Alignas(16) unsigned char g_dom[DOM_BYTES];

static bool envelope_ok(const club_request_t *request) {
    return core_str_eq(request->method, core_str_from_cstr("POST")) &&
           core_str_eq(request->host, core_str_from_cstr("api.cloudflare.com")) && dj_path_ok(request->path) &&
           core_str_eq(request->content_type, core_str_from_cstr("application/json")) &&
           dj_authorization_ok(request->authorization);
}

static bool is_write(dj_sql_t sql) { return sql >= DJ_SQL_UPDATE && sql <= DJ_SQL_BOOK; }

static const json_value_t *statement(core_str_t body, core_arena_t *arena, dj_sql_t *sql) {
    const json_value_t *root = NULL;
    core_str_t text;
    *sql = DJ_SQL_UNKNOWN;
    if (json_parse(arena, body, NULL, &root, NULL) != JSON_OK || json_type(root) != JSON_OBJECT) return NULL;
    if (json_len(root) != 2 || !json_get_str(json_obj_get(root, core_str_from_cstr("sql")), &text)) return NULL;
    *sql = dj_sql_of(text);
    return json_obj_get(root, core_str_from_cstr("params"));
}

static bool limited(dj_sql_t sql, dj_answer_t *answer, core_buf_t *out) {
    if (dj_site.fault != DJ_FAULT_LIMITED || dj_site.fault_sql != sql || dj_site.fault_times == 0) return false;
    dj_site.fault_times--;
    answer->status = 429;
    answer->retry_after_s = dj_site.retry_after_s;
    core_buf_put_str(out, core_str_from_cstr("rate limited"));
    return true;
}

static void lose_if_asked(dj_sql_t sql, dj_answer_t *answer) {
    if (dj_site.fault != DJ_FAULT_LOST || dj_site.fault_sql != sql || dj_site.fault_times == 0) return;
    dj_site.fault_times--;
    answer->delivered = false;
}

static void refuse(core_buf_t *out, dj_answer_t *answer, uint16_t status, int64_t code, const char *message) {
    core_buf_truncate(out, 0);
    out->overflow = false;
    dj_answer_error(out, code, message);
    answer->status = status;
    dj_site.errors++;
}

static void answer_write(dj_sql_t sql, const json_value_t *params, core_buf_t *out, dj_answer_t *answer) {
    json_writer_t writer;
    int64_t changes = 0;
    const char *refusal = dj_serve_write(sql, params, &changes);
    if (refusal != NULL) {
        refuse(out, answer, 400, CONSTRAINT_CODE, refusal);
        return;
    }
    if (changes > 0) dj_site.writes++;
    dj_answer_open(&writer, out);
    (void)dj_answer_close(&writer, changes);
}

static void answer_pull(dj_sql_t sql, const json_value_t *params, core_buf_t *out, dj_answer_t *answer) {
    json_writer_t writer;
    dj_answer_open(&writer, out);
    if (!dj_serve_pull(sql, params, &writer) || !dj_answer_close(&writer, 0)) {
        refuse(out, answer, 400, CONSTRAINT_CODE, "D1_ERROR: wrong number of parameter bindings");
    }
}

static void answer_statement(core_str_t body, core_buf_t *out, dj_answer_t *answer) {
    core_arena_t arena;
    dj_sql_t sql;
    const json_value_t *params;
    if (!core_arena_init(&arena, g_dom, sizeof g_dom)) return;
    params = statement(body, &arena, &sql);
    if (sql == DJ_SQL_UNKNOWN || json_type(params) != JSON_ARRAY) {
        refuse(out, answer, 400, CONSTRAINT_CODE, "near \"?\": syntax error at offset 0: SQLITE_ERROR");
        return;
    }
    dj_site.served[sql]++;
    if (limited(sql, answer, out)) return;
    if (is_write(sql))
        answer_write(sql, params, out, answer);
    else
        answer_pull(sql, params, out, answer);
    lose_if_asked(sql, answer);
}

dj_answer_t dj_serve(const club_request_t *request, char *body, size_t cap) {
    dj_answer_t answer = {true, 200, 0, 0};
    core_buf_t out;
    dj_site.exchanges++;
    if (!core_buf_init(&out, body, cap)) return answer;
    if (!envelope_ok(request)) {
        refuse(&out, &answer, 401, AUTH_CODE, "Authentication error");
    } else {
        answer_statement(request->body, &out, &answer);
    }
    answer.body_len = out.len;
    return answer;
}

bool dj_param_text(const json_value_t *params, size_t index, core_str_t *out) {
    return json_get_str(json_at(params, index), out);
}

bool dj_param_int(const json_value_t *params, size_t index, int64_t *out) {
    return json_get_i64(json_at(params, index), out);
}

bool dj_param_null(const json_value_t *params, size_t index) { return json_type(json_at(params, index)) == JSON_NULL; }
