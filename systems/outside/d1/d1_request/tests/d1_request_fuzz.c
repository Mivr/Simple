#include <stdlib.h>
#include <string.h>

#include "systems/outside/d1/d1_request/tests/d1_request_direct.h"
#include "systems/outside/d1/d1_request/tests/d1_request_fuzz_input.h"
#include "systems/outside/d1/d1_request/tests/d1_request_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FOLDS_MASK = 7, KIT_MARK = 0xF8, OPERATIONS = 9, RAW_OPERATION = 0xFF, SERVICE_MARK = 0xF0, MS_POOL = 10,
       BUDGET_POOL = 6, FACT_ROOM = 8192, MICROS = 1000000, SHORT_MASK = 0x1F };

static const int64_t from_ms[MS_POOL] = {INT64_MIN, -1, 0, 1, 1796119500250, 7258118399999, 7258118400000, INT64_MAX,
                                         86399999, 371086902374400000};
static const uint32_t budgets[BUDGET_POOL] = {0, 1, 10000, 15000, 15001, UINT32_MAX};
static const char want_path[] = "/client/v4/accounts/0123456789abcdef0123456789abcdef/d1/database/"
                                "4f1e2d3c-5b6a-4978-8a9b-0c1d2e3f4a5b/query";

static fuzz_fold folds[FOLDS_MASK + 1];
static model_request expected;
static bench_sent sent;
static _Alignas(8) unsigned char fact_room[FACT_ROOM];

static void require(bool holds) {
    if (!holds) abort();
}

static void page_arg(fuzz_input *input, uint8_t *arg) {
    d1_arg_page page;
    memset(&page, 0, sizeof page);
    page.page = d1_request_fuzz_byte(input) % 3u;
    memcpy(page.after_row, d1_request_fuzz_id(d1_request_fuzz_byte(input)), D1_ID_BYTES);
    page.flags = d1_request_fuzz_byte(input);
    memcpy(arg, &page, sizeof page);
}

static void changed_arg(fuzz_input *input, uint8_t *arg) {
    d1_arg_changed changed;
    memset(&changed, 0, sizeof changed);
    changed.from_ms = from_ms[d1_request_fuzz_byte(input) % MS_POOL];
    changed.page = d1_request_fuzz_byte(input) % 3u;
    memcpy(changed.from_id, d1_request_fuzz_id(d1_request_fuzz_byte(input)), D1_ID_BYTES);
    memcpy(arg, &changed, sizeof changed);
}

static void missing_arg(fuzz_input *input, uint8_t *arg) {
    d1_arg_missing missing;
    memset(&missing, 0, sizeof missing);
    memcpy(missing.after, d1_request_fuzz_id(d1_request_fuzz_byte(input)), D1_ID_BYTES);
    memcpy(missing.upto, d1_request_fuzz_id(d1_request_fuzz_byte(input)), D1_ID_BYTES);
    missing.from_lowest = d1_request_fuzz_byte(input) % 3u;
    missing.count = d1_request_fuzz_byte(input);
    memcpy(arg, &missing, sizeof missing);
}

static void change_arg(fuzz_input *input, const outside_venue_venue *venue, uint8_t *arg) {
    static outside_venue_outbound outbound;
    d1_arg_change change;
    uint32_t number = 1u + d1_request_fuzz_byte(input) % 5u;
    uint8_t rounds = d1_request_fuzz_byte(input);
    memset(&change, 0, sizeof change);
    change.change = number;
    change.kind = RESERVATIONS_KIND_UPDATE;
    if (outside_venue_outbound_of(venue, number, &outbound)) model_change_arg(&outbound, rounds, &change);
    memcpy(arg, &change, sizeof change);
}

static void spoil_arg(fuzz_input *input, uint8_t *arg) {
    uint8_t mark = d1_request_fuzz_byte(input);
    uint8_t place = d1_request_fuzz_byte(input);
    if ((mark & 0x80) != 0) arg[place % sizeof(d1_arg_change)] ^= (uint8_t)(mark | 1u);
}

static uint16_t operation_of(fuzz_input *input) {
    uint8_t pick = d1_request_fuzz_byte(input);
    if (pick == RAW_OPERATION) return fuzz_u16(input);
    return (uint16_t)(pick % OPERATIONS);
}

static outcall_go go_of(fuzz_input *input, const outside_venue_venue *venue, bool kit) {
    uint8_t arg[D1_ARG_BYTES] = {0};
    uint16_t operation = operation_of(input);
    uint8_t service = d1_request_fuzz_byte(input);
    outcall_go outgoing;
    if (operation == D1_OP_RESV_CHANGED) changed_arg(input, arg);
    else if (operation == D1_OP_RESV_MISSING) missing_arg(input, arg);
    else if (operation == D1_OP_CHECK || operation == D1_OP_PUSH) change_arg(input, venue, arg);
    else page_arg(input, arg);
    spoil_arg(input, arg);
    outgoing = d1_request_bench_go_of(operation, arg);
    if ((service & SERVICE_MARK) == SERVICE_MARK) outgoing.service = service & 0x0F;
    outgoing.budget_ms = budgets[d1_request_fuzz_byte(input) % BUDGET_POOL];
    outgoing.starts = d1_request_fuzz_byte(input);
    if (kit && outgoing.budget_ms > OUTCALL_BUDGET_MAX_MS) outgoing.budget_ms = OUTCALL_BUDGET_MAX_MS;
    return outgoing;
}

static bool same(core_str_t got, const char *want, size_t len) { return got.len == len && memcmp(got.ptr, want, len) == 0; }

static void check_fixed(const outcall_go *outgoing) {
    uint32_t budget = outgoing->budget_ms > OUTCALL_BUDGET_MAX_MS ? (uint32_t)OUTCALL_BUDGET_MAX_MS : outgoing->budget_ms;
    require(sent.fixed.starts == outgoing->starts && sent.fixed.start_by_us == outgoing->start_by_us);
    require(sent.fixed.deadline_us == outgoing->deadline_us && sent.fixed.budget_ms == budget);
    require(sent.fixed.answer_max == OUTCALL_ANSWER_MAX && sent.fixed.capture_bytes == 0);
    require(sent.fixed.to_blob == (outgoing->operation <= D1_OP_SERIES ? 1u : 0u));
    require(same(sent.parts.method, "POST", 4) && same(sent.parts.host, "api.cloudflare.com", 18));
    require(same(sent.parts.type, "application/json", 16));
}

static void check_sent(const outcall_go *outgoing) {
    check_fixed(outgoing);
    require(same(sent.path, want_path, strlen(want_path)));
    require(same(sent.auth, "Bearer example-token-not-real", strlen("Bearer example-token-not-real")));
    require(same(sent.body, expected.body, expected.len));
}

static void fold_direct(size_t count) {
    d1_request_direct_open();
    for (size_t index = 0; index < count; index++) {
        uint32_t length = fuzz_fold_payload(&folds[index], fact_room, sizeof fact_room);
        if (length > 0) d1_request_direct_fold(folds[index].kind, fact_room, length, folds[index].time_us);
    }
}

static void fold_kit(size_t count) {
    require(d1_request_bench_open());
    for (size_t index = 0; index < count; index++) {
        uint32_t length = fuzz_fold_payload(&folds[index], fact_room, sizeof fact_room);
        d1_request_bench_at(folds[index].time_us / MICROS);
        if (length > 0) (void)d1_request_bench_fold(folds[index].kind, fact_room, length);
    }
    d1_request_bench_at(BENCH_AT_UTC);
}

static void run_direct(fuzz_input *input, size_t count) {
    direct_setup setup = {.scratch_bytes = sizeof(d1_request_scratch)};
    bool short_scratch;
    outcall_go outgoing;
    fold_direct(count);
    outgoing = go_of(input, direct_venue(), false);
    short_scratch = (d1_request_fuzz_byte(input) & SHORT_MASK) == SHORT_MASK;
    if (short_scratch) setup.scratch_bytes = d1_request_module.scratch_bytes - 1;
    require(d1_request_direct_go(&outgoing, &setup));
    if (short_scratch || !d1_request_model_build(direct_venue(), &outgoing, &expected)) {
        require(direct_refused());
        return;
    }
    require(d1_request_direct_sent(&sent));
    check_sent(&outgoing);
}

static void run_kit(fuzz_input *input, size_t count) {
    outcall_go outgoing;
    fold_kit(count);
    outgoing = go_of(input, d1_request_bench_venue(), true);
    require(d1_request_bench_step_go(&outgoing) == EVTEST_OK);
    if (!d1_request_model_build(d1_request_bench_venue(), &outgoing, &expected)) {
        require(d1_request_bench_refused());
        return;
    }
    require(d1_request_bench_sent_of(&sent));
    check_sent(&outgoing);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_input input = {.data = data, .size = size, .place = 0};
    uint8_t head = d1_request_fuzz_byte(&input);
    size_t count = head & FOLDS_MASK;
    fuzz_input_init();
    for (size_t index = 0; index < count; index++) fuzz_read_fold(&input, &folds[index]);
    if ((head & KIT_MARK) == KIT_MARK) run_kit(&input, count);
    else run_direct(&input, count);
    return 0;
}
