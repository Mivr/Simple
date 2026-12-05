#include <string.h>

#include "systems/outside/d1/d1_request/src/d1_request_rules.h"

enum { HMAC_CLOSES = 4, PLACEHOLDER_BYTES = 2 };

static const char method[] = "POST";
static const char host[] = "api.cloudflare.com";
static const char content_type[] = "application/json";

static core_str_t literal(const char *text) { return core_str_from_cstr(text); }

static cred_writer *writer_over(d1_request_work *work, core_buf_t *out, char *room, size_t cap) {
    memset(&work->template_writer, 0, sizeof work->template_writer);
    if (!core_buf_init(out, room, cap)) return NULL;
    work->template_writer.out = out;
    return &work->template_writer;
}

static bool finished(const cred_writer *writer) { return !core_buf_overflow(writer->out) && writer->depth == 0; }

static bool path_template(d1_request_work *work) {
    cred_writer *writer = writer_over(work, &work->path, work->path_room, sizeof work->path_room);
    if (writer == NULL) return false;
    cred_put_literal(writer, literal("/client/v4/accounts/"));
    cred_put_name(writer, CRED_SECRET, literal("D1_ACCOUNT"));
    cred_put_literal(writer, literal("/d1/database/"));
    cred_put_name(writer, CRED_SECRET, literal("D1_DATABASE"));
    cred_put_literal(writer, literal("/query"));
    return finished(writer);
}

static bool auth_template(d1_request_work *work) {
    cred_writer *writer = writer_over(work, &work->auth, work->auth_room, sizeof work->auth_room);
    if (writer == NULL) return false;
    cred_open(writer, CRED_GROUP, 0);
    cred_put_literal(writer, literal("Bearer "));
    cred_put_name(writer, CRED_SECRET, literal("D1_TOKEN"));
    cred_close(writer);
    return finished(writer);
}

static void manage_token(cred_writer *writer, const uint8_t resv[D1_ID_BYTES]) {
    char uuid[D1_REQUEST_UUID_ROOM];
    size_t len = d1_request_uuid_text(resv, uuid);
    cred_open(writer, CRED_JSON_STRING, 0);
    cred_open(writer, CRED_BASE64URL, 0);
    cred_open(writer, CRED_TRUNCATE, D1_REQUEST_TOKEN_RAW_BYTES);
    cred_open(writer, CRED_HMAC_SHA256, 0);
    cred_open(writer, CRED_HEX_DECODE, 0);
    cred_put_name(writer, CRED_SECRET, literal("D1_MANAGE_KEY"));
    cred_close(writer);
    cred_put_literal(writer, (core_str_t){uuid, len});
    for (int closes = 0; closes < HMAC_CLOSES; closes++) cred_close(writer);
}

static bool body_template(d1_request_work *work) {
    cred_writer *writer = writer_over(work, &work->body, work->body_room, sizeof work->body_room);
    core_str_t json = core_buf_str(&work->json);
    size_t token_at = work->token_at;
    if (writer == NULL) return false;
    if (token_at == D1_REQUEST_NO_TOKEN) {
        cred_put_literal(writer, json);
        return finished(writer);
    }
    if (token_at + PLACEHOLDER_BYTES > json.len) return false;
    cred_put_literal(writer, (core_str_t){json.ptr, token_at});
    manage_token(writer, work->change.request.resv);
    cred_put_literal(writer, (core_str_t){json.ptr + token_at + PLACEHOLDER_BYTES, json.len - token_at - PLACEHOLDER_BYTES});
    return finished(writer);
}

bool d1_request_templates(d1_request_work *work) {
    return path_template(work) && auth_template(work) && body_template(work);
}

uint32_t d1_request_tail_bytes(const d1_request_work *work) {
    size_t sum = (sizeof method - 1) + (sizeof host - 1) + (sizeof content_type - 1);
    sum += core_buf_len(&work->path) + core_buf_len(&work->auth) + core_buf_len(&work->body);
    return (uint32_t)sum;
}

void d1_request_fixed_of(const d1_request_work *work, const ev_head *head, const outcall_go *event,
                         outcall_request *fixed) {
    memset(fixed, 0, sizeof *fixed);
    fixed->starts = event->starts;
    fixed->go_seq = head->seq;
    fixed->start_by_us = event->start_by_us;
    fixed->deadline_us = event->deadline_us;
    fixed->budget_ms = event->budget_ms <= OUTCALL_BUDGET_MAX_MS ? event->budget_ms : (uint32_t)OUTCALL_BUDGET_MAX_MS;
    fixed->answer_max = OUTCALL_ANSWER_MAX;
    fixed->method_bytes = (uint16_t)(sizeof method - 1);
    fixed->host_bytes = (uint16_t)(sizeof host - 1);
    fixed->path_bytes = (uint16_t)core_buf_len(&work->path);
    fixed->type_bytes = (uint16_t)(sizeof content_type - 1);
    fixed->auth_bytes = (uint16_t)core_buf_len(&work->auth);
    fixed->body_bytes = (uint32_t)core_buf_len(&work->body);
    fixed->to_blob = d1_request_is_change(event->operation) ? 0u : 1u;
}

static unsigned char *put_part(unsigned char *place, const void *bytes, size_t len) {
    if (len > 0) memcpy(place, bytes, len);
    return place + len;
}

void d1_request_tail_of(const d1_request_work *work, unsigned char *tail) {
    unsigned char *place = put_part(tail, method, sizeof method - 1);
    place = put_part(place, host, sizeof host - 1);
    place = put_part(place, work->path_room, core_buf_len(&work->path));
    place = put_part(place, content_type, sizeof content_type - 1);
    place = put_part(place, work->auth_room, core_buf_len(&work->auth));
    (void)put_part(place, work->body_room, core_buf_len(&work->body));
}
