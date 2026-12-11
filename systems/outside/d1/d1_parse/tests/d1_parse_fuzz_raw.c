#include <stdlib.h>
#include <string.h>

#include "systems/outside/d1/d1_parse/tests/d1_parse_direct.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_model.h"

enum { RESV_ROWS_MOST = 24, BROKEN = 8, BROKEN_SPREAD = 16 };

enum { STATUSES = 10, OPERATIONS = 9, TICKS_MOST = 15, ARG_AT = 4, HASH_MARK = 0x6B, KINDS = 4 };

static const uint16_t statuses[STATUSES] = {200, 200, 200, 400, 409, 500, 503, 401, 429, 0};

static void require(bool holds) {
    if (!holds) abort();
}

typedef struct broken_value {
    size_t column;
    const char *value;
} broken_value;

static const broken_value broken[BROKEN] = {
    {FX_COL_ID, "\"00000000-0000-0000-0000-000000000000\""}, {FX_COL_TBL, "7"}, {FX_COL_PARTY, "\"3\""},
    {FX_COL_PARTY, "3.5"}, {FX_COL_ARRIVAL, "\"9:15\""}, {FX_COL_STATUS, "\"pending\""}, {FX_COL_NAME, "42"},
    {FX_COL_LANG, "{\"code\":\"en\"}"}};

static void fold_brands_counted(uint8_t count) {
    static _Alignas(8) unsigned char record[sizeof(d1_brands_set) + D1_BRANDS_TAIL_MAX];
    static d1_parse_brands defaults;
    d1_brands_set fixed = {.count = count};
    uint32_t row_bytes = D1_BRAND_ROW_BYTES;
    bench_default_brands(&defaults);
    memcpy(record, &fixed, sizeof fixed);
    memcpy(record + sizeof fixed, defaults.brand, sizeof defaults.brand[0] * defaults.count);
    require(d1_parse_direct_fold(D1_BRANDS_SET, record, D1_BRANDS_SET_BYTES + row_bytes * defaults.count) != 0);
    require(memcmp(direct_brands(), &defaults, sizeof defaults) == 0);
}

static void fold_extremes(void) {
    static outcall_go request;
    static d1_parse_next next;
    static d1_pull_again again;
    outcall_answered answered;
    outcall_result result;
    outcall_done lost;
    calendar_put_event event;
    memset(&request, 0xFF, sizeof request);
    memset(&next, 0xFF, sizeof next);
    memset(&again, 0xFF, sizeof again);
    memset(&answered, 0xFF, sizeof answered);
    memset(&result, 0xFF, sizeof result);
    memset(&lost, 0xFF, sizeof lost);
    memset(&event, 0xFF, sizeof event);
    require(d1_parse_direct_fold(D1_OUTCALL_GO, &request, sizeof request) != 0);
    require(d1_parse_direct_fold(OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT, &event, sizeof event) != 0);
    require(d1_parse_direct_fold(D1_PARSE_NEXT, &next, sizeof next) != 0);
    require(d1_parse_direct_fold(D1_OUTCALL_ANSWERED, &answered, sizeof answered) != 0);
    require(d1_parse_direct_fold(D1_PULL_AGAIN, &again, sizeof again) != 0);
    require(d1_parse_direct_fold(D1_OUTCALL_RESULT, &result, sizeof result) != 0);
    require(d1_parse_direct_fold(D1_OUTCALL_DONE, &lost, sizeof lost) != 0);
}

static void refuse_extremes(uint8_t selector) {
    ev_step_refused refusal;
    const unsigned char *bytes;
    memset(&refusal, 0, sizeof refusal);
    refusal.origin_seq = selector % 3u == 0 ? UINT64_MAX : (uint64_t)(selector % 12u);
    refusal.origin_system = 3;
    require(direct_step(EV_KIND_STEP_REFUSED, &refusal, sizeof refusal));
    require(d1_parse_direct_count(D1_PULL_AGAIN) <= 1);
    bytes = direct_record(D1_PULL_AGAIN, 0, NULL, NULL);
    if (bytes != NULL) {
        d1_pull_again again;
        memcpy(&again, bytes, sizeof again);
        require(again.operation >= D1_OP_RESV_CHANGED && again.operation <= D1_OP_SERIES);
    }
    direct_forget();
}

static void open_walk(uint64_t go_seq, const uint8_t *arg, uint8_t selector) {
    static d1_parse_next next;
    static outcall_answered answered;
    answered = direct_answered_of();
    require(d1_parse_direct_fold(D1_OUTCALL_ANSWERED, &answered, sizeof answered) != 0);
    memset(&next, 0, sizeof next);
    next.go_seq = go_seq;
    next.call = BENCH_CALL;
    next.operation = (uint16_t)(1u + selector % 5u);
    next.rows = selector % 2u == 0 ? UINT32_MAX : (uint32_t)selector * 63u;
    next.offset = selector % 3u == 0 ? UINT32_MAX : selector;
    memset(next.hash, HASH_MARK, sizeof next.hash);
    memcpy(next.arg, arg, sizeof next.arg);
    require(d1_parse_direct_fold(D1_PARSE_NEXT, &next, sizeof next) != 0);
}

static bool all_zero(const uint8_t *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static void check_result(bool parsed) {
    outcall_result result;
    for (uint32_t tick = 0; tick < TICKS_MOST && !direct_result(NULL); tick++) require(direct_tick());
    require(d1_parse_direct_count(D1_OUTCALL_RESULT) == (parsed ? 1u : 0u));
    if (!parsed) return;
    require(direct_result(&result));
    require(result.outcome <= OUTCALL_OUTCOME_MAX && result.exchanged <= 1 && result.http_status <= OUTCALL_STATUS_MAX);
    require(result.outcome == OUTCALL_OUTCOME_OK || all_zero(result.done_arg, sizeof result.done_arg));
    require(result.retry_after_s <= 3600 && direct_most_windows() <= 1);
}

static void kit_agrees(uint16_t operation, const uint8_t *arg, uint16_t status, core_str_t text) {
    outcall_result direct, kit;
    uint8_t outcome;
    if (text.len > OUTCALL_ANSWERED_TAIL_MAX || !direct_result(&direct) || !d1_parse_bench_open()) return;
    outcome = d1_parse_bench_call(operation, arg, status, text);
    if (outcome == UINT8_MAX) return;
    require(bench_result(&kit));
    require(kit.outcome == direct.outcome && kit.commands == direct.commands);
    require(memcmp(kit.done_arg, direct.done_arg, sizeof kit.done_arg) == 0);
}

static size_t read_arg(const uint8_t *data, size_t size, uint8_t arg[D1_ARG_BYTES]) {
    bool given = (data[3] & 8u) != 0 && size >= ARG_AT + D1_ARG_BYTES;
    memset(arg, 0, D1_ARG_BYTES);
    arg[offsetof(d1_arg_change, kind)] = (uint8_t)(1u + (data[3] >> 4) % KINDS);
    if (given) memcpy(arg, data + ARG_AT, D1_ARG_BYTES);
    return given ? ARG_AT + D1_ARG_BYTES : ARG_AT;
}

static void answer_raw(uint16_t status, bool blob, core_str_t text) {
    outcall_answered answered = direct_answered_of();
    answered.status = status;
    if (blob || text.len > OUTCALL_ANSWERED_TAIL_MAX) require(d1_parse_direct_answered(&answered, text));
    else require(direct_answer_inline(status, text));
}

void fuzz_raw_case(const uint8_t *data, size_t size) {
    uint8_t arg[D1_ARG_BYTES];
    uint16_t operation = (uint16_t)(data[1] % OPERATIONS), status = statuses[data[2] % STATUSES];
    bool blob = (data[3] & 1u) != 0, extreme = (data[3] & 2u) != 0, walking = (data[3] & 4u) != 0;
    size_t start = read_arg(data, size, arg);
    core_str_t text = {(const char *)data + start, size - start};
    uint64_t go_seq;
    require(d1_parse_direct_open());
    if (extreme) fold_extremes();
    if (extreme) fold_brands_counted(data[2] | 2u);
    if (extreme) refuse_extremes(data[2]);
    go_seq = d1_parse_direct_go(operation, arg);
    if (walking) open_walk(go_seq, arg, data[2]);
    answer_raw(status, blob, text);
    check_result(operation >= D1_OP_RESV_CHANGED && operation <= D1_OP_PUSH);
    if (!walking && !blob) kit_agrees(operation, arg, status, text);
}

static uint32_t resv_rows(const uint8_t *data, size_t size, fx_row *rows, uint32_t *kept) {
    uint32_t count = 0;
    for (size_t place = 1; place < size && count < RESV_ROWS_MOST; place++) {
        uint8_t pick = (uint8_t)(data[place] % BROKEN_SPREAD);
        rows[count] = fx_resv_row(fx_quoted(fx_resv_one));
        if (pick < BROKEN) rows[count].value[broken[pick].column] = broken[pick].value;
        if (pick == BROKEN) rows[count].tail = ",\"party\":5";
        *kept += pick <= BROKEN ? 0u : 1u;
        count++;
    }
    return count;
}

void fuzz_resv_case(const uint8_t *data, size_t size) {
    static fx_row rows[RESV_ROWS_MOST];
    uint8_t arg[D1_ARG_BYTES];
    outcall_result result;
    d1_done_page done;
    uint32_t kept = 0, count;
    d1_parse_fx_reset();
    count = resv_rows(data, size, rows, &kept);
    memset(arg, 0, sizeof arg);
    require(d1_parse_direct_open() && d1_parse_direct_go(D1_OP_RESV_ALL, arg) != 0);
    require(direct_answer_inline(BENCH_HTTP_OK, fx_answer(rows, count)));
    require(direct_result(&result) && result.outcome == OUTCALL_OUTCOME_OK);
    memcpy(&done, result.done_arg, sizeof done);
    require(d1_parse_direct_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT) == kept);
    require(done.rows == count && done.skipped == count - kept);
}
