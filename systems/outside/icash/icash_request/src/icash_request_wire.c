#include <string.h>

#include "systems/outside/icash/icash_request/src/icash_request_part.h"

static const char method[] = "POST";
static const char host[] = "v5.icash.bg";
static const char content_type[] = "application/x-www-form-urlencoded";
static const char path_prefix[] = "/clientapi/v1/";
static const char session_name[] = "data.session_id";

static const char *const method_names[] = {
    "login",           "get-sale-items",   "operations-list",      "operations-list",
    "operations-list", "get-operation",    "add-sale-item",        "update-sale-item",
    "get-sale-item-groups", "add-sale-item-group", "add-sale-item-group",
};

_Static_assert(sizeof method_names / sizeof method_names[0] == ICASH_OP_GROUP_UPDATE + 1, "one method name per op");

static core_str_t text(const char *value) { return core_str_from_cstr(value); }

static cred_writer *writer_over(icash_request_work *work, core_buf_t *out, char *room, size_t cap) {
    memset(&work->writer, 0, sizeof work->writer);
    if (!core_buf_init(out, room, cap)) return NULL;
    work->writer.out = out;
    return &work->writer;
}

static bool finished(const cred_writer *writer) { return !core_buf_overflow(writer->out) && writer->depth == 0; }

static bool path_template(icash_request_work *work) {
    cred_writer *writer = writer_over(work, &work->path, work->path_room, sizeof work->path_room);
    if (writer == NULL || work->operation > ICASH_OP_GROUP_UPDATE) return false;
    cred_put_literal(writer, text(path_prefix));
    cred_put_literal(writer, text(method_names[work->operation]));
    return finished(writer);
}

static bool capture_template(icash_request_work *work) {
    cred_writer *writer = writer_over(work, &work->capture, work->capture_room, sizeof work->capture_room);
    if (writer == NULL) return false;
    if (work->operation != ICASH_OP_LOGIN) return true;
    cred_put_name(writer, CRED_TAKEN, text(session_name));
    cred_put_plain(writer, CRED_PLAIN_TEXT, ICASH_REQUEST_STATUS_MOST, text("status"));
    cred_put_plain(writer, CRED_PLAIN_TEXT, ICASH_REQUEST_MESSAGE_MOST, text("error_message"));
    return finished(writer);
}

static void percent_of(cred_writer *writer, uint8_t kind, const char *name) {
    cred_open(writer, CRED_PERCENT, 0);
    cred_put_name(writer, kind, text(name));
    cred_close(writer);
}

static void signature(cred_writer *writer, core_str_t nonce) {
    cred_open(writer, CRED_HEX_UPPER, 0);
    cred_open(writer, CRED_HMAC_SHA256, 0);
    cred_put_name(writer, CRED_SECRET, text("ICASH_SECRET"));
    cred_open(writer, CRED_GROUP, 0);
    cred_put_literal(writer, nonce);
    cred_put_name(writer, CRED_SECRET, text("ICASH_WAREHOUSE"));
    cred_put_name(writer, CRED_SECRET, text("ICASH_KEY"));
    cred_close(writer);
    cred_close(writer);
    cred_close(writer);
}

static void signed_head(icash_request_work *work, cred_writer *writer) {
    core_buf_t digits;
    core_str_t nonce = {work->nonce_text, 0};
    if (core_buf_init(&digits, work->nonce_text, sizeof work->nonce_text)) core_buf_put_u64(&digits, (uint64_t)work->nonce);
    nonce.len = core_buf_len(&digits);
    cred_put_literal(writer, text("api_key="));
    percent_of(writer, CRED_SECRET, "ICASH_KEY");
    cred_put_literal(writer, text("&nonce="));
    cred_put_literal(writer, nonce);
    cred_put_literal(writer, text("&signature="));
    signature(writer, nonce);
}

static bool body_template(icash_request_work *work) {
    cred_writer *writer = writer_over(work, &work->body, work->body_room, sizeof work->body_room);
    if (writer == NULL || work->nonce <= 0) return false;
    signed_head(work, writer);
    if (work->operation == ICASH_OP_LOGIN) {
        cred_put_literal(writer, text("&WareHouseID="));
        percent_of(writer, CRED_SECRET, "ICASH_WAREHOUSE");
        cred_put_literal(writer, text("&UserID="));
        percent_of(writer, CRED_SECRET, "ICASH_USER");
        return finished(writer);
    }
    cred_put_literal(writer, text("&ses="));
    percent_of(writer, CRED_TAKEN, session_name);
    cred_put_literal(writer, core_buf_str(&work->fields));
    return finished(writer);
}

bool icash_request_templates(icash_request_work *work) {
    return path_template(work) && capture_template(work) && body_template(work);
}

uint32_t icash_request_tail_bytes(const icash_request_work *work) {
    size_t sum = (sizeof method - 1) + (sizeof host - 1) + (sizeof content_type - 1);
    sum += core_buf_len(&work->path) + core_buf_len(&work->capture) + core_buf_len(&work->body);
    return (uint32_t)sum;
}

void icash_request_fixed_of(const icash_request_work *work, const ev_head *head, const outcall_go *event,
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
    fixed->capture_bytes = (uint16_t)core_buf_len(&work->capture);
    fixed->body_bytes = (uint32_t)core_buf_len(&work->body);
    fixed->to_blob = icash_request_is_list(work->operation) ? 1u : 0u;
}

static unsigned char *put_part(unsigned char *place, const void *bytes, size_t len) {
    if (len > 0) memcpy(place, bytes, len);
    return place + len;
}

void icash_request_tail_of(const icash_request_work *work, unsigned char *tail) {
    unsigned char *place = put_part(tail, method, sizeof method - 1);
    place = put_part(place, host, sizeof host - 1);
    place = put_part(place, work->path_room, core_buf_len(&work->path));
    place = put_part(place, content_type, sizeof content_type - 1);
    place = put_part(place, work->capture_room, core_buf_len(&work->capture));
    (void)put_part(place, work->body_room, core_buf_len(&work->body));
}
