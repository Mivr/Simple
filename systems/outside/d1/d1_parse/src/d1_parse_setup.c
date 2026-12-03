#include <string.h>

#include "systems/outside/d1/d1_parse/src/d1_parse_rules.h"

enum {
    CLIENT_FIRST = 400, CLIENT_LAST = 499, SERVER_FIRST = 500, SERVER_LAST = 599, HTTP_UNAUTHORIZED = 401,
    HTTP_FORBIDDEN = 403, HTTP_LIMITED = 429
};

enum { READ_NOTHING, READ_ANSWER, READ_ERROR };

static const uint32_t event_columns = 1u << D1_PARSE_COL_ID | 1u << D1_PARSE_COL_STARTS | 1u << D1_PARSE_COL_ENDS |
                                      1u << D1_PARSE_COL_BRAND | 1u << D1_PARSE_COL_STATUS | 1u << D1_PARSE_COL_NAME |
                                      1u << D1_PARSE_COL_SERIES | 1u << D1_PARSE_COL_EXTRA |
                                      1u << D1_PARSE_COL_SOLD_OUT | 1u << D1_PARSE_COL_KIND;
static const uint32_t series_columns = 1u << D1_PARSE_COL_ID | 1u << D1_PARSE_COL_NAME;
static const uint32_t resv_columns =
    1u << D1_PARSE_COL_ID | 1u << D1_PARSE_COL_EVENT | 1u << D1_PARSE_COL_TBL | 1u << D1_PARSE_COL_PARTY |
    1u << D1_PARSE_COL_ARRIVAL | 1u << D1_PARSE_COL_STATUS | 1u << D1_PARSE_COL_CANCELLED |
    1u << D1_PARSE_COL_CREATED | 1u << D1_PARSE_COL_UPDATED | 1u << D1_PARSE_COL_LANG | 1u << D1_PARSE_COL_NAME |
    1u << D1_PARSE_COL_PHONE | 1u << D1_PARSE_COL_EMAIL | 1u << D1_PARSE_COL_NOTES | 1u << D1_PARSE_COL_REASON;

bool d1_parse_arg_ok(uint16_t operation, const uint8_t *arg) {
    d1_arg_page page;
    d1_arg_changed changed;
    d1_arg_missing missing;
    d1_arg_change change;
    memcpy(&page, arg, sizeof page);
    memcpy(&changed, arg, sizeof changed);
    memcpy(&missing, arg, sizeof missing);
    memcpy(&change, arg, sizeof change);
    if (operation == D1_OP_RESV_CHANGED) return d1_parse_all_zero(changed.reserved, sizeof changed.reserved);
    if (operation == D1_OP_RESV_MISSING) return d1_parse_all_zero(missing.reserved, sizeof missing.reserved);
    if (operation == D1_OP_RESV_ALL || operation == D1_OP_EVENTS || operation == D1_OP_SERIES) {
        return d1_parse_all_zero(page.reserved, sizeof page.reserved);
    }
    if (operation != D1_OP_CHECK && operation != D1_OP_PUSH) return false;
    return d1_parse_all_zero(change.reserved, sizeof change.reserved) && change.kind >= RESERVATIONS_KIND_UPDATE &&
           change.kind <= RESERVATIONS_KIND_BOOK;
}

static void setup_page(d1_parse_walker *walker, uint8_t family, uint32_t columns, uint16_t limit) {
    d1_arg_page page;
    memcpy(&page, walker->arg, sizeof page);
    walker->family = family;
    walker->columns = columns;
    walker->page.limit = limit;
    walker->page.flags = page.flags;
    walker->page.has_prev = page.page > 0;
    memcpy(walker->page.prev, page.after_row, D1_ID_BYTES);
    memcpy(walker->page.after_issued, page.after_issued, D1_ID_BYTES);
}

static void setup_unpaged(d1_parse_walker *walker) {
    if (walker->operation == D1_OP_RESV_CHANGED) {
        walker->family = D1_PARSE_RESV;
        walker->columns = resv_columns | 1u << D1_PARSE_COL_KEY;
        walker->page.limit = D1_PARSE_RESV_PAGE;
    }
    if (walker->operation == D1_OP_RESV_MISSING) walker->family = D1_PARSE_MISSING;
    if (walker->operation == D1_OP_RESV_MISSING) walker->columns = 1u << D1_PARSE_COL_ID;
    if (walker->operation == D1_OP_CHECK) walker->family = D1_PARSE_RESV;
    if (walker->operation == D1_OP_CHECK) walker->columns = resv_columns;
}

static void setup_operation(d1_parse_walker *walker) {
    d1_arg_change change;
    memcpy(&change, walker->arg, sizeof change);
    walker->kind = change.kind;
    if (walker->operation == D1_OP_EVENTS) setup_page(walker, D1_PARSE_EVENT, event_columns, D1_PARSE_EVENTS_PAGE);
    if (walker->operation == D1_OP_SERIES) setup_page(walker, D1_PARSE_SERIES, series_columns, D1_PARSE_SERIES_PAGE);
    if (walker->operation == D1_OP_RESV_ALL) setup_page(walker, D1_PARSE_RESV, resv_columns, D1_PARSE_RESV_PAGE);
    setup_unpaged(walker);
}

void d1_parse_walker_start(d1_parse_walker *walker, uint16_t operation, const uint8_t *arg) {
    memset(walker, 0, sizeof *walker);
    walker->operation = operation;
    memcpy(walker->arg, arg, sizeof walker->arg);
    walker->envelope.error_row = D1_PARSE_ERROR_ROWS;
    setup_operation(walker);
}

static bool in_range(uint16_t status, uint16_t first, uint16_t last) { return status >= first && status <= last; }

static uint8_t unread_outcome(uint16_t http_status) {
    if (http_status == HTTP_UNAUTHORIZED || http_status == HTTP_FORBIDDEN) return OUTCALL_OUTCOME_UNAUTHORIZED;
    if (http_status == HTTP_LIMITED) return OUTCALL_OUTCOME_LIMITED;
    return in_range(http_status, SERVER_FIRST, SERVER_LAST) ? OUTCALL_OUTCOME_UNREACHABLE : OUTCALL_OUTCOME_REFUSED;
}

static int read_mode(uint16_t operation, uint16_t http_status, uint8_t *outcome) {
    bool erred = in_range(http_status, CLIENT_FIRST, SERVER_LAST);
    *outcome = unread_outcome(http_status);
    if (http_status == D1_PARSE_HTTP_OK) return READ_ANSWER;
    if (*outcome == OUTCALL_OUTCOME_UNAUTHORIZED || *outcome == OUTCALL_OUTCOME_LIMITED) return READ_NOTHING;
    return operation == D1_OP_PUSH && erred ? READ_ERROR : READ_NOTHING;
}

static bool envelope_whole(const d1_parse_envelope *envelope) {
    return !envelope->shape_bad && envelope->success && envelope->result_seen && !envelope->result_failed;
}

static bool read_whole(const d1_parse_walker *walker, int mode, int walked) {
    if (walked != D1_PARSE_COMPLETE) return false;
    return mode == READ_ERROR ? !walker->envelope.shape_bad : envelope_whole(&walker->envelope);
}

static uint8_t unreadable(int mode, uint16_t http_status) {
    if (mode == READ_ERROR && http_status >= SERVER_FIRST) return OUTCALL_OUTCOME_UNREACHABLE;
    return OUTCALL_OUTCOME_BAD_ANSWER;
}

uint8_t d1_parse_answer(d1_parse_walker *walker, uint16_t http_status, core_str_t body, uint8_t done[D1_DONE_BYTES]) {
    uint8_t outcome;
    int mode = read_mode(walker->operation, http_status, &outcome);
    int walked;
    if (mode == READ_NOTHING) return outcome;
    if (body.ptr == NULL) return OUTCALL_OUTCOME_BAD_ANSWER;
    if (mode == READ_ANSWER && !d1_parse_put_brands(walker)) return OUTCALL_OUTCOME_BAD_ANSWER;
    walked = d1_parse_walk_run(walker, body);
    if (walked == D1_PARSE_PAUSED) return D1_PARSE_OUTCOME_PAUSED;
    if (!read_whole(walker, mode, walked)) return unreadable(mode, http_status);
    return d1_parse_finish(walker, http_status, done);
}
