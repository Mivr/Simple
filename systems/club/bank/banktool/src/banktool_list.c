#include "systems/club/bank/banktool/src/banktool_internal.h"

typedef struct {
    uint8_t status;
    uint32_t request;
    uint32_t offset;
} list_query_t;

typedef struct {
    const char *word;
    uint8_t status;
    banktool_noun_t noun;
} status_word_t;

static const char *const list_names[] = {"status", "request_id", "offset"};
static const status_word_t status_words[] = {
    {"open", PAYREQ_REQUESTED, {"open payment request", "open payment requests"}},
    {"paid", PAYREQ_PAID, {"paid payment request", "paid payment requests"}},
    {"cancelled", PAYREQ_CANCELLED, {"cancelled payment request", "cancelled payment requests"}},
    {"all", PAYREQ_UNKNOWN, {"payment request", "payment requests"}},
};

static const status_word_t *status_named(core_str_t word) {
    size_t position;
    for (position = 0; position < sizeof status_words / sizeof status_words[0]; position++) {
        if (core_str_eq(word, core_str_from_cstr(status_words[position].word))) return &status_words[position];
    }
    return NULL;
}

static const status_word_t *status_of(uint8_t status) {
    size_t position;
    for (position = 0; position < sizeof status_words / sizeof status_words[0]; position++) {
        if (status_words[position].status == status) return &status_words[position];
    }
    return &status_words[0];
}

static bool status_arg(const json_value_t *args, uint8_t *status, core_buf_t *text) {
    const json_value_t *given = banktool_arg(args, "status");
    const status_word_t *named = NULL;
    core_str_t word;
    *status = PAYREQ_REQUESTED;
    if (given == NULL) return true;
    if (json_get_str(given, &word)) named = status_named(word);
    if (named == NULL) return banktool_fail(text, "status: give open, paid, cancelled or all.");
    *status = named->status;
    return true;
}

static bool list_args(const banktool_run_t *run, const json_value_t *args, list_query_t *query, core_buf_t *text) {
    if (!banktool_args_object(args, text)) return false;
    if (!banktool_args_known(args, list_names, sizeof list_names / sizeof list_names[0], text)) return false;
    if (!status_arg(args, &query->status, text)) return false;
    if (!banktool_arg_request(run, args, false, &query->request, text)) return false;
    return banktool_arg_offset(args, PAYREQ_CAP, &query->offset, text);
}

static void put_header(core_buf_t *text, uint8_t status, size_t matched) {
    const status_word_t *word = status_of(status);
    if (matched == 0) {
        banktool_put(text, "No ");
        banktool_put(text, word->noun.many);
        banktool_put_line(text, ".");
        return;
    }
    banktool_put_count(text, matched, word->noun);
    banktool_put_line(text, ".");
}

static size_t put_page(core_buf_t *text, const banktool_run_t *run, size_t got, size_t limit) {
    size_t position;
    for (position = 0; position < got; position++) {
        size_t mark = core_buf_len(text);
        banktool_put_request_line(text, run, run->ctx->requests[position]);
        if (core_buf_len(text) <= limit) continue;
        core_buf_truncate(text, mark);
        return position;
    }
    return got;
}

static void write_list(core_buf_t *text, banktool_run_t *run, const list_query_t *query) {
    size_t start = core_buf_len(text), matched = 0, shown, got;
    got = payreq_list(run->payreq, query->status, query->offset, run->ctx->requests, BANKTOOL_PAGE_LINES, &matched);
    put_header(text, query->status, matched);
    shown = put_page(text, run, got, banktool_limit(start));
    if (query->offset + shown < matched) {
        banktool_put_not_shown(text, matched - query->offset - shown, query->offset + shown);
    }
}

static void write_one(core_buf_t *text, const banktool_run_t *run, uint32_t request) {
    const payreq_record_t *record = payreq_get(run->payreq, request);
    banktool_put(text, "Request ");
    banktool_put_u64(text, request);
    banktool_put(text, ": ");
    banktool_put_state(text, run, record);
    banktool_put_line(text, ".");
    banktool_put_request_line(text, run, record);
    if (record->status != PAYREQ_REQUESTED) return;
    banktool_put_line(text, "Pay it in the Viva app:");
    banktool_put_pay_block(text, run, banktool_record_iban(record), record->amount_cents,
                           payreq_reason(run->texts, request));
}

bool banktool_list_requests(banktool_run_t *run, const json_value_t *args, core_buf_t *text) {
    list_query_t query = {PAYREQ_REQUESTED, 0, 0};
    if (!list_args(run, args, &query, text)) return false;
    if (query.request != 0) {
        write_one(text, run, query.request);
    } else {
        write_list(text, run, &query);
    }
    return true;
}
