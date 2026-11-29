#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/club/d1/d1wire/tests/d1fx.h"

enum {
    OPS = 8,
    STATUSES = 12,
    CHANGES = 4,
    HEAD_BYTES = 3,
    REAL_ARG = 1,
    SEEDED = 64,
    ROUNDS_SHIFT = 3,
    ROUNDS_MASK = 7,
    EDIT_BYTES = 3,
    SEED_ROOM = 8192,
    BYTE_VALUES = 256,
    COMMANDS_KEPT = 512,
    ARRIVAL_LATE = 1335,
    PARTY_TWO = 2
};

_Static_assert(D1_PARSE_ARENA_BYTES <= 16384, "parse uses at most 16 KiB of arena");

static const uint16_t statuses[STATUSES] = {200, 200, 200, 400, 409, 500, 503, 401, 403, 429, 302, 0};
static const char reason_prefix[] = "website: ";
static const char notes[] = "Тиха маса";

typedef struct {
    club_net_outcome_t outcome;
    size_t rejections;
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    size_t n_commands;
    ev_t commands[COMMANDS_KEPT];
} run_t;

static cal_slice_t g_cal;
static resv_slice_t g_resv;
static resv_texts_t g_texts;
static uint32_t g_change[CHANGES];
static bool g_ready;
static char g_seed[OPS][SEED_ROOM];
static size_t g_seed_len[OPS];
static char g_body[SEED_ROOM];
static run_t g_first;
static run_t g_again;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool good) {
    if (!good) abort();
}

static resv_request_t request_of(uint8_t kind, const char *resv) {
    resv_request_t request;
    memset(&request, 0, sizeof request);
    request.at_utc = D1FX_NOW + 60;
    request.person = D1FX_PERSON;
    request.kind = kind;
    if (resv != NULL) d1fx_id(resv, request.resv);
    if (kind == RESV_UPDATE) {
        request.fields = RESV_F_TABLE | RESV_F_ARRIVAL | RESV_F_NOTES;
        request.texts = RESV_T_NOTES;
        request.arrival_min = ARRIVAL_LATE;
        memcpy(request.table, "C7", 2);
    }
    if (kind == RESV_CANCEL || kind == RESV_REINSTATE) request.fields = RESV_F_STATUS;
    if (kind == RESV_CANCEL) request.texts = RESV_T_REASON;
    return request;
}

static resv_request_t booking(void) {
    resv_request_t request = request_of(RESV_BOOK, NULL);
    d1fx_id(d1fx_event_a, request.event);
    memcpy(request.table, "A1", 2);
    memcpy(request.lang, "bg", 2);
    request.fields = RESV_F_BOOK;
    request.texts = RESV_T_NAME;
    request.party = PARTY_TWO;
    request.arrival_min = ARRIVAL_LATE;
    return request;
}

static void prepare_changes(void) {
    const char *texts[RESV_TEXT_FIELDS] = {"Иван Пример", NULL, NULL, notes, "Гостът се обади"};
    const char *resv_c = d1fx_numbered_id("2b7e1516-28ae-4d2a-9f15-88094f3c", 3);
    static resv_request_t requests[CHANGES];
    require(d1fx_put_resv(d1fx_resv_a, d1fx_event_a, RESV_ACTIVE));
    require(d1fx_put_resv(d1fx_resv_b, d1fx_event_b, RESV_CANCELLED));
    require(d1fx_put_resv(resv_c, d1fx_event_a, RESV_ACTIVE));
    requests[0] = request_of(RESV_UPDATE, d1fx_resv_a);
    requests[1] = request_of(RESV_REINSTATE, d1fx_resv_b);
    requests[2] = request_of(RESV_CANCEL, resv_c);
    requests[3] = booking();
    for (size_t pos = 0; pos < CHANGES; pos++) {
        g_change[pos] = d1fx_request(&requests[pos], texts);
        require(g_change[pos] != 0);
    }
}

static void restore(void) {
    if (d1fx_n_commands() > 0) {
        *d1fx_cal() = g_cal;
        *d1fx_resv() = g_resv;
        *d1fx_texts() = g_texts;
    }
    d1fx_forget_commands();
}

static void keep_seed(uint16_t operation, core_str_t doc) {
    require(doc.len <= SEED_ROOM);
    memcpy(g_seed[operation], doc.ptr, doc.len);
    g_seed_len[operation] = doc.len;
}

static void resv_seeds(void) {
    static d1fx_row_t rows[2];
    rows[0] = d1fx_resv_row(d1fx_quoted(d1fx_resv_a));
    rows[1] = d1fx_resv_row(d1fx_quoted(d1fx_resv_b));
    rows[1].value[D1FX_COL_STATUS] = "\"cancelled\"";
    rows[1].value[D1FX_COL_CANCELLED] = "\"2026-12-02T09:15:00Z\"";
    rows[1].value[D1FX_COL_REASON] = "\"Гостът се обади\"";
    keep_seed(0, d1fx_answer(rows, 2));
    keep_seed(D1_OP_RESV_ALL, d1fx_answer(rows, 2));
    keep_seed(D1_OP_CHECK, d1fx_answer(rows, 1));
    rows[0].value[D1FX_COL_K] = "\"2026-12-01T10:05:00.250\"";
    rows[1].value[D1FX_COL_K] = "\"2026-12-01T10:05:01.000\"";
    keep_seed(D1_OP_RESV_CHANGED, d1fx_answer(rows, 2));
}

static void calendar_seeds(void) {
    static d1fx_row_t rows[2];
    rows[0] = d1fx_event_row(d1fx_quoted(d1fx_event_a));
    rows[1] = d1fx_event_row(d1fx_quoted(d1fx_event_b));
    rows[1].value[D1FX_COL_SERIES] = "\"33333333-0000-4000-8000-000000000001\"";
    keep_seed(D1_OP_EVENTS, d1fx_answer(rows, 2));
    rows[0] = d1fx_series_row("\"33333333-0000-4000-8000-000000000001\"", "\"Петъчни вечери\"");
    rows[1] = d1fx_series_row("\"33333333-0000-4000-8000-000000000002\"", "\"Jazz Sundays\"");
    keep_seed(D1_OP_SERIES, d1fx_answer(rows, 2));
    memset(rows, 0, sizeof rows);
    rows[0].value[D1FX_COL_ID] = d1fx_quoted(d1fx_resv_a);
    rows[1].value[D1FX_COL_ID] = d1fx_quoted(d1fx_resv_b);
    keep_seed(D1_OP_RESV_MISSING, d1fx_answer(rows, 2));
    keep_seed(D1_OP_PUSH, d1fx_str("{\"result\":null,\"success\":false,\"errors\":[{\"code\":7500,\"message\":"
                                   "\"UNIQUE constraint failed: reservations.id\"}],\"messages\":[]}"));
}

static bool is_change_op(uint16_t operation) { return operation == D1_OP_CHECK || operation == D1_OP_PUSH; }

static void require_seeds_read(void) {
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    uint8_t arg[CLUB_NET_ARG_BYTES];
    memset(arg, 0, sizeof arg);
    for (uint16_t operation = D1_OP_RESV_CHANGED; operation < D1_OP_CHECK; operation++) {
        club_net_wanted_t wanted = d1fx_wanted(operation, arg, sizeof arg);
        size_t before = d1fx_rejections();
        require(d1fx_parse(&wanted, 200, (core_str_t){g_seed[operation], g_seed_len[operation]}, done) == CLUB_NET_OK);
        require((operation == D1_OP_RESV_MISSING || d1fx_n_commands() > 0) && d1fx_rejections() == before);
        restore();
    }
}

static void prepare(void) {
    d1fx_reset();
    require(d1fx_prepare());
    resv_seeds();
    calendar_seeds();
    prepare_changes();
    require(d1fx_rejections() == 0);
    d1fx_forget_commands();
    g_cal = *d1fx_cal();
    g_resv = *d1fx_resv();
    g_texts = *d1fx_texts();
    require_seeds_read();
    g_ready = true;
}


static club_net_wanted_t wanted_of(uint16_t operation, uint8_t mode, const uint8_t *raw, size_t count) {
    static resv_outbound_t outbound;
    d1_arg_change_t arg;
    uint8_t page[CLUB_NET_ARG_BYTES];
    if ((mode & REAL_ARG) == 0) return d1fx_wanted(operation, raw, count);
    if (!is_change_op(operation)) {
        memset(page, 0, sizeof page);
        page[offsetof(d1_arg_page_t, flags)] = (uint8_t)((mode >> 1) & (D1_PAGE_GAPS_OK | D1_PAGE_EMPTY_OK));
        return d1fx_wanted(operation, page, sizeof page);
    }
    memset(&arg, 0, sizeof arg);
    require(resv_outbound(d1fx_resv(), d1fx_texts(), g_change[(mode >> 1) % CHANGES], &outbound));
    require(d1wire_change_arg(&outbound, (uint8_t)((mode >> ROUNDS_SHIFT) & ROUNDS_MASK), &arg));
    return d1fx_wanted(operation, &arg, sizeof arg);
}

static void keep_run(run_t *run, club_net_outcome_t outcome, const uint8_t *done) {
    run->outcome = outcome;
    memcpy(run->done, done, sizeof run->done);
    run->n_commands = d1fx_n_commands();
    for (size_t pos = 0; pos < run->n_commands && pos < COMMANDS_KEPT; pos++) run->commands[pos] = *d1fx_command_at(pos);
}

static bool all_zero(const uint8_t *bytes, size_t count) {
    for (size_t pos = 0; pos < count; pos++) {
        if (bytes[pos] != 0) return false;
    }
    return true;
}

static bool reason_is_fixed(const resv_outcome_t *outcome) {
    size_t len = strlen(reason_prefix);
    if (memchr(outcome->reason, 0, sizeof outcome->reason) == NULL) return false;
    if (memcmp(outcome->reason, reason_prefix, len) != 0) return false;
    for (size_t pos = len; pos < sizeof outcome->reason && outcome->reason[pos] != 0; pos++) {
        if ((unsigned char)outcome->reason[pos] >= 0x80) return false;
    }
    return true;
}

static bool command_allowed(uint16_t operation, uint16_t type) {
    bool calendar = type >= CAL_PUT_EVENT && type <= CAL_DROP_SERIES_GAP;
    bool mirror = type == RESV_PUT || type == RESV_PUT_TEXT || type == RESV_PUT_CANCELLED || type == RESV_DROP;
    bool outcome = type == RESV_APPLY || type == RESV_FAIL;
    if (operation == D1_OP_EVENTS || operation == D1_OP_SERIES) return calendar;
    if (operation == D1_OP_PUSH) return outcome;
    if (operation == D1_OP_CHECK) return outcome || (mirror && type != RESV_DROP);
    return mirror;
}

static void require_command(uint16_t operation, const club_net_wanted_t *wanted, const ev_t *command, bool last) {
    const ev_type_t *row = d1fx_row_of(command->h.type);
    uint8_t payload[EV_PAYLOAD_BYTES];
    resv_outcome_t outcome;
    d1_arg_change_t arg;
    require(row != NULL && ev_get(command, row, payload, row->payload));
    require(command_allowed(operation, command->h.type));
    if (command->h.type != RESV_APPLY && command->h.type != RESV_FAIL) return;
    memcpy(&arg, wanted->arg, sizeof arg);
    memcpy(&outcome, payload, sizeof outcome);
    require(last && outcome.change == arg.change);
    require(command->h.type == RESV_APPLY || reason_is_fixed(&outcome));
}

static void require_done(uint16_t operation, const club_net_wanted_t *wanted, const run_t *run) {
    d1_arg_change_t arg;
    d1_done_change_t done;
    if (run->outcome != CLUB_NET_OK) {
        require(all_zero(run->done, sizeof run->done));
        return;
    }
    if (!is_change_op(operation)) {
        require(run->done[0] == D1_DONE_ROWS || run->done[0] == D1_DONE_EMPTY_REFUSED);
        return;
    }
    memcpy(&arg, wanted->arg, sizeof arg);
    memcpy(&done, run->done, sizeof done);
    require(done.verdict >= D1_DONE_APPLIED && done.verdict <= D1_DONE_UNSURE && done.change == arg.change);
}

static void require_run(uint16_t operation, const club_net_wanted_t *wanted, const run_t *run, bool real) {
    require(run->outcome <= CLUB_NET_NOT_CONFIGURED);
    require(run->n_commands <= COMMANDS_KEPT);
    require_done(operation, wanted, run);
    for (size_t pos = 0; pos < run->n_commands; pos++) {
        require_command(operation, wanted, &run->commands[pos], pos + 1 == run->n_commands);
    }
    require(!real || run->rejections == 0);
}

static void parse_into(run_t *run, const club_net_wanted_t *wanted, uint16_t status, core_str_t body) {
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    size_t before = d1fx_rejections();
    memset(done, 0xA5, sizeof done);
    keep_run(run, d1fx_parse(wanted, status, body, done), done);
    run->rejections = d1fx_rejections() - before;
}

static bool same_run(const run_t *first, const run_t *again) {
    size_t count = first->n_commands < COMMANDS_KEPT ? first->n_commands : COMMANDS_KEPT;
    return first->outcome == again->outcome && memcmp(first->done, again->done, sizeof first->done) == 0 &&
           first->n_commands == again->n_commands && memcmp(first->commands, again->commands, count * sizeof(ev_t)) == 0;
}

static core_str_t seeded_body(uint16_t operation, const uint8_t *edits, size_t count) {
    size_t len = g_seed_len[operation];
    memcpy(g_body, g_seed[operation], len);
    for (size_t pos = 0; pos + EDIT_BYTES <= count && len > 0; pos += EDIT_BYTES) {
        g_body[(edits[pos] | (size_t)edits[pos + 1] << 8) % len] = (char)edits[pos + 2];
    }
    if (count % EDIT_BYTES == 1 && len > 0) len = len * edits[count - 1] / BYTE_VALUES;
    return (core_str_t){g_body, len};
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint16_t operation, status;
    uint8_t mode;
    size_t arg_bytes;
    club_net_wanted_t wanted;
    core_str_t body;
    if (!g_ready) prepare();
    if (size < HEAD_BYTES) return 0;
    restore();
    operation = (uint16_t)(data[0] % OPS);
    status = statuses[data[1] % STATUSES];
    mode = data[2];
    arg_bytes = size - HEAD_BYTES < CLUB_NET_ARG_BYTES ? size - HEAD_BYTES : CLUB_NET_ARG_BYTES;
    if ((mode & REAL_ARG) != 0) arg_bytes = 0;
    wanted = wanted_of(operation, mode, data + HEAD_BYTES, arg_bytes);
    body = (core_str_t){(const char *)data + HEAD_BYTES + arg_bytes, size - HEAD_BYTES - arg_bytes};
    if ((mode & SEEDED) != 0) body = seeded_body(operation, (const uint8_t *)body.ptr, body.len);
    parse_into(&g_first, &wanted, status, body);
    require_run(operation, &wanted, &g_first, (mode & REAL_ARG) != 0 || !is_change_op(operation));
    restore();
    parse_into(&g_again, &wanted, status, body);
    require(same_run(&g_first, &g_again));
    return 0;
}
