#include <string.h>

#include "systems/outside/viva/viva_request/src/viva_request_part.h"

static const char method_get[] = "GET";
static const char method_post[] = "POST";
static const char host_classic[] = "www.vivapayments.com";
static const char host_accounts[] = "accounts.vivapayments.com";
static const char host_api[] = "api.vivapayments.com";
static const char type_form[] = "application/x-www-form-urlencoded";
static const char type_json[] = "application/json";
static const char token_name[] = "access_token";
static const char lifetime_name[] = "expires_in";

static core_str_t text(const char *value) { return core_str_from_cstr(value); }

static core_str_t method_of(uint16_t operation) {
    return text(viva_request_is_search(operation) ? method_post : method_get);
}

static core_str_t host_of(uint16_t operation) {
    if (operation == VIVA_OP_TOKEN) return text(host_accounts);
    return text(operation == VIVA_OP_ACCOUNT_TXNS ? host_api : host_classic);
}

static core_str_t type_of(uint16_t operation) {
    if (operation == VIVA_OP_TOKEN) return text(type_form);
    return text(operation == VIVA_OP_ACCOUNT_TXNS ? type_json : "");
}

static cred_writer *writer_over(viva_request_work *work, core_buf_t *out, char *room, size_t cap) {
    memset(&work->writer, 0, sizeof work->writer);
    if (!core_buf_init(out, room, cap)) return NULL;
    work->writer.out = out;
    return &work->writer;
}

static bool finished(const cred_writer *writer) { return !core_buf_overflow(writer->out) && writer->depth == 0; }

static bool literal_template(viva_request_work *work, core_buf_t *out, char *room, size_t cap) {
    cred_writer *writer = writer_over(work, out, room, cap);
    if (writer == NULL) return false;
    if (core_buf_len(&work->text) > 0) cred_put_literal(writer, core_buf_str(&work->text));
    return finished(writer);
}

static void basic(cred_writer *writer, uint8_t user_kind, const char *user, const char *password) {
    cred_open(writer, CRED_GROUP, 0);
    cred_put_literal(writer, text("Basic "));
    cred_open(writer, CRED_BASE64, 0);
    cred_open(writer, CRED_GROUP, 0);
    cred_put_name(writer, user_kind, text(user));
    cred_put_literal(writer, text(":"));
    cred_put_name(writer, CRED_SECRET, text(password));
    cred_close(writer);
    cred_close(writer);
    cred_close(writer);
}

static bool auth_template(viva_request_work *work) {
    cred_writer *writer = writer_over(work, &work->auth, work->auth_room, sizeof work->auth_room);
    uint16_t operation = work->plan.operation;
    if (writer == NULL) return false;
    if (operation == VIVA_OP_ACCOUNT_TXNS) {
        cred_open(writer, CRED_GROUP, 0);
        cred_put_literal(writer, text("Bearer "));
        cred_put_name(writer, CRED_TAKEN, text(token_name));
        cred_close(writer);
    } else if (operation == VIVA_OP_TOKEN) {
        basic(writer, CRED_SECRET, "VIVA_ACCOUNT_CLIENT_ID", "VIVA_ACCOUNT_CLIENT_SECRET");
    } else {
        basic(writer, CRED_IDENTITY, "VIVA_MERCHANT_ID", "VIVA_API_KEY");
    }
    return finished(writer);
}

static bool capture_template(viva_request_work *work) {
    cred_writer *writer = writer_over(work, &work->capture, work->capture_room, sizeof work->capture_room);
    if (writer == NULL) return false;
    if (work->plan.operation != VIVA_OP_TOKEN) return true;
    cred_put_name(writer, CRED_TAKEN, text(token_name));
    cred_put_plain(writer, CRED_PLAIN_NUMBER, VIVA_TOKEN_LIFE_MAX_S, text(lifetime_name));
    return finished(writer);
}

static bool reset_text(viva_request_work *work) {
    return core_buf_init(&work->text, work->text_room, sizeof work->text_room);
}

bool viva_request_templates(viva_request_work *work) {
    if (!reset_text(work) || !viva_request_path_text(&work->plan, &work->text)) return false;
    if (!literal_template(work, &work->path, work->path_room, sizeof work->path_room)) return false;
    if (!auth_template(work) || !capture_template(work)) return false;
    if (!reset_text(work) || !viva_request_body_text(&work->plan, &work->text)) return false;
    return literal_template(work, &work->body, work->body_room, sizeof work->body_room);
}

uint32_t viva_request_tail_bytes(const viva_request_work *work) {
    uint16_t operation = work->plan.operation;
    size_t sum = method_of(operation).len + host_of(operation).len + type_of(operation).len;
    sum += core_buf_len(&work->path) + core_buf_len(&work->auth) + core_buf_len(&work->capture);
    return (uint32_t)(sum + core_buf_len(&work->body));
}

void viva_request_fixed_of(const viva_request_work *work, const ev_head *head, const outcall_go *event,
                           outcall_request *fixed) {
    uint16_t operation = work->plan.operation;
    memset(fixed, 0, sizeof *fixed);
    fixed->starts = event->starts;
    fixed->go_seq = head->seq;
    fixed->start_by_us = event->start_by_us;
    fixed->deadline_us = event->deadline_us;
    fixed->budget_ms = event->budget_ms <= OUTCALL_BUDGET_MAX_MS ? event->budget_ms : (uint32_t)OUTCALL_BUDGET_MAX_MS;
    fixed->answer_max = OUTCALL_ANSWER_MAX;
    fixed->method_bytes = (uint16_t)method_of(operation).len;
    fixed->host_bytes = (uint16_t)host_of(operation).len;
    fixed->path_bytes = (uint16_t)core_buf_len(&work->path);
    fixed->type_bytes = (uint16_t)type_of(operation).len;
    fixed->auth_bytes = (uint16_t)core_buf_len(&work->auth);
    fixed->capture_bytes = (uint16_t)core_buf_len(&work->capture);
    fixed->body_bytes = (uint32_t)core_buf_len(&work->body);
    fixed->to_blob = operation == VIVA_OP_TOKEN ? 0u : 1u;
}

static unsigned char *put_part(unsigned char *place, core_str_t part) {
    if (part.len > 0) memcpy(place, part.ptr, part.len);
    return place + part.len;
}

void viva_request_tail_of(const viva_request_work *work, unsigned char *tail) {
    uint16_t operation = work->plan.operation;
    unsigned char *place = put_part(tail, method_of(operation));
    place = put_part(place, host_of(operation));
    place = put_part(place, core_buf_str(&work->path));
    place = put_part(place, type_of(operation));
    place = put_part(place, core_buf_str(&work->auth));
    place = put_part(place, core_buf_str(&work->capture));
    (void)put_part(place, core_buf_str(&work->body));
}
