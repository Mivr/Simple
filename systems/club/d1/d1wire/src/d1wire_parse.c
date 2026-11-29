#include <string.h>

#include "systems/club/d1/d1wire/src/d1wire_internal.h"

enum {
    HTTP_OK = 200,
    HTTP_UNAUTHORIZED = 401,
    HTTP_FORBIDDEN = 403,
    HTTP_LIMITED = 429,
    CLIENT_FIRST = 400,
    CLIENT_LAST = 499,
    SERVER_FIRST = 500,
    SERVER_LAST = 599,
    WALK_ALIGN = 16
};

typedef enum { READ_NOTHING, READ_ANSWER, READ_ERROR } read_t;

static uint32_t bit(uint8_t column) { return 1u << column; }

static const uint32_t event_columns = 1u << D1_COL_ID | 1u << D1_COL_STARTS | 1u << D1_COL_ENDS |
                                      1u << D1_COL_BRAND | 1u << D1_COL_STATUS | 1u << D1_COL_NAME |
                                      1u << D1_COL_SERIES | 1u << D1_COL_EXTRA | 1u << D1_COL_SOLD_OUT |
                                      1u << D1_COL_KIND;
static const uint32_t series_columns = 1u << D1_COL_ID | 1u << D1_COL_NAME;
static const uint32_t resv_columns = 1u << D1_COL_ID | 1u << D1_COL_EVENT | 1u << D1_COL_TBL |
                                     1u << D1_COL_PARTY | 1u << D1_COL_ARRIVAL | 1u << D1_COL_STATUS |
                                     1u << D1_COL_CANCELLED | 1u << D1_COL_CREATED | 1u << D1_COL_UPDATED |
                                     1u << D1_COL_LANG | 1u << D1_COL_NAME | 1u << D1_COL_PHONE |
                                     1u << D1_COL_EMAIL | 1u << D1_COL_NOTES | 1u << D1_COL_REASON;

static void setup_page(d1_walk_t *walk, d1_family_t family, uint32_t columns, uint16_t limit) {
    d1_arg_page_t page;
    memcpy(&page, walk->arg, sizeof page);
    walk->family = family;
    walk->columns = columns;
    walk->limit = limit;
    walk->flags = page.flags;
    walk->has_prev = page.page > 0;
    memcpy(walk->prev, page.after_row, D1_ID_BYTES);
    memcpy(walk->after_issued, page.after_issued, D1_ID_BYTES);
}

static void setup_op(d1_walk_t *walk) {
    d1_arg_change_t change;
    memcpy(&change, walk->arg, sizeof change);
    switch (walk->operation) {
    case D1_OP_EVENTS: setup_page(walk, D1_FAMILY_EVENT, event_columns, D1_EVENTS_PAGE); break;
    case D1_OP_SERIES: setup_page(walk, D1_FAMILY_SERIES, series_columns, D1_SERIES_PAGE); break;
    case D1_OP_RESV_ALL: setup_page(walk, D1_FAMILY_RESV, resv_columns, D1_RESV_PAGE); break;
    case D1_OP_RESV_CHANGED:
        walk->family = D1_FAMILY_RESV;
        walk->columns = resv_columns | bit(D1_COL_K);
        walk->limit = D1_RESV_PAGE;
        break;
    case D1_OP_RESV_MISSING:
        walk->family = D1_FAMILY_MISSING;
        walk->columns = bit(D1_COL_ID);
        break;
    case D1_OP_CHECK: walk->family = D1_FAMILY_RESV; walk->columns = resv_columns; walk->kind = change.kind; break;
    default: walk->family = D1_FAMILY_NONE; walk->kind = change.kind; break;
    }
}

static d1_walk_t *walk_start(const d1wire_session_t *session, const club_net_wanted_t *wanted, core_arena_t *arena,
                             const club_commands_t *out) {
    d1_walk_t *walk = core_arena_alloc(arena, D1_PARSE_ARENA_BYTES, WALK_ALIGN);
    if (walk == NULL) return NULL;
    memset(walk, 0, sizeof *walk);
    walk->session = session;
    walk->out = out;
    walk->operation = wanted->op;
    memcpy(walk->arg, wanted->arg, sizeof walk->arg);
    walk->error_row = D1_ERROR_ROWS;
    setup_op(walk);
    return walk;
}

static bool put_brands(d1_walk_t *walk) {
    d1_arg_page_t page;
    size_t count = walk->session->n_brands < D1_BRANDS_MAX ? walk->session->n_brands : D1_BRANDS_MAX;
    memcpy(&page, walk->arg, sizeof page);
    if (walk->operation != D1_OP_EVENTS || page.page != 0) return true;
    for (size_t pos = 0; pos < count; pos++) {
        const cal_brand_t *brand = &walk->session->brand[pos].brand;
        if (!d1_issue(walk, CAL_PUT_BRAND, brand, sizeof *brand)) return false;
    }
    return true;
}

static read_t read_mode(uint16_t operation, uint16_t http_status, club_net_outcome_t *outcome) {
    bool client = http_status >= CLIENT_FIRST && http_status <= CLIENT_LAST;
    bool server = http_status >= SERVER_FIRST && http_status <= SERVER_LAST;
    *outcome = CLUB_NET_REFUSED;
    if (http_status == HTTP_OK) return READ_ANSWER;
    if (http_status == HTTP_UNAUTHORIZED || http_status == HTTP_FORBIDDEN) *outcome = CLUB_NET_UNAUTHORIZED;
    else if (http_status == HTTP_LIMITED) *outcome = CLUB_NET_LIMITED;
    else if (operation == D1_OP_PUSH && (client || server)) return READ_ERROR;
    else if (server) *outcome = CLUB_NET_UNREACHABLE;
    return READ_NOTHING;
}

static bool parse_args_ok(const void *session, const club_net_wanted_t *wanted, core_str_t body,
                          const core_arena_t *arena, const club_commands_t *out, const uint8_t *done_arg) {
    if (session == NULL || wanted == NULL || arena == NULL || out == NULL || done_arg == NULL) return false;
    return out->command != NULL && (body.ptr != NULL || body.len == 0) && d1_wanted_ok(wanted);
}

static club_net_outcome_t read_body(d1_walk_t *walk, uint16_t http_status, core_str_t body, read_t mode,
                                    uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]) {
    d1_walk_rc_t result;
    bool server = http_status >= SERVER_FIRST;
    if (mode == READ_ANSWER && !put_brands(walk)) return CLUB_NET_BAD_ANSWER;
    result = d1_walk(walk, body);
    if (mode == READ_ERROR && (result != D1_WALK_COMPLETE || walk->shape_bad)) {
        return server ? CLUB_NET_UNREACHABLE : CLUB_NET_BAD_ANSWER;
    }
    if (mode == READ_ANSWER && (result != D1_WALK_COMPLETE || walk->shape_bad || !walk->success ||
                                !walk->result_seen || walk->result_failed)) {
        return CLUB_NET_BAD_ANSWER;
    }
    return d1_finish(walk, mode == READ_ANSWER ? HTTP_OK : http_status, done_arg);
}

club_net_outcome_t d1wire_parse(void *session, const club_net_wanted_t *wanted, uint16_t http_status, core_str_t body,
                                core_arena_t *arena, const club_commands_t *out,
                                uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]) {
    club_net_outcome_t outcome;
    read_t mode;
    d1_walk_t *walk;
    if (done_arg != NULL) memset(done_arg, 0, CLUB_NET_DONE_ARG_BYTES);
    if (!parse_args_ok(session, wanted, body, arena, out, done_arg)) return CLUB_NET_BAD_ANSWER;
    mode = read_mode(wanted->op, http_status, &outcome);
    if (mode == READ_NOTHING) return outcome;
    walk = walk_start(session, wanted, arena, out);
    if (walk == NULL) return CLUB_NET_BAD_ANSWER;
    outcome = read_body(walk, http_status, body, mode, done_arg);
    if (outcome != CLUB_NET_OK) memset(done_arg, 0, CLUB_NET_DONE_ARG_BYTES);
    return outcome;
}
