#include <string.h>

#include "systems/money/bank/catalog/bank_limits.h"
#include "systems/outside/viva/viva_request/tests/viva_request_fuzz_input.h"

enum { MOMENTS = 14, DAYS = 8, PAGES = 5, WALLETS = 4, BUDGETS = 6, OPERATIONS = 7, RAW = 0xFF, NEAR_MASK = 0x3FFFF };

static const int64_t moments[MOMENTS] = {INT64_MIN, -1, 0, 1, VIVA_REQUEST_DEFAULT_HISTORY_S,
                                         VIVA_REQUEST_DEFAULT_HISTORY_S + 1, BENCH_WINTER_NOW, BENCH_SUMMER_NOW,
                                         BENCH_WINTER_FROM, 1774745999, 7258031999, 7258032000, INT64_MAX,
                                         BENCH_WINTER_FROM + VIVA_REQUEST_WINDOW_LIMIT_S};
static const int32_t days[DAYS] = {INT32_MIN, BANK_DAY_MIN - 1, BANK_DAY_MIN, BENCH_OCTOBER_FIRST, 20500,
                                   BANK_DAY_MAX, BANK_DAY_MAX + 1, INT32_MAX};
static const uint32_t pages[PAGES] = {0, 1, 3, 20, UINT32_MAX};
static const uint64_t wallets[WALLETS] = {0, 4471002, 1, UINT64_MAX};
static const uint32_t budgets[BUDGETS] = {0, 1, 10000, 15000, 15001, UINT32_MAX};

uint8_t viva_request_fuzz_byte(fuzz_input *input) { return input->place < input->size ? input->data[input->place++] : 0; }

uint16_t viva_request_fuzz_u16(fuzz_input *input) {
    uint16_t low = viva_request_fuzz_byte(input);
    return (uint16_t)(low | (uint16_t)viva_request_fuzz_byte(input) << 8);
}

uint64_t viva_request_fuzz_u64(fuzz_input *input) {
    uint64_t value = 0;
    for (int shift = 0; shift < 64; shift += 8) value |= (uint64_t)viva_request_fuzz_byte(input) << shift;
    return value;
}

int64_t fuzz_moment(fuzz_input *input, int64_t near) {
    uint8_t pick = viva_request_fuzz_byte(input);
    if (pick == RAW) return (int64_t)viva_request_fuzz_u64(input);
    if ((pick & 0x80) != 0) return near + (int64_t)(viva_request_fuzz_u64(input) & NEAR_MASK) - NEAR_MASK / 2;
    return moments[pick % MOMENTS];
}

viva_parse_config fuzz_config(fuzz_input *input) {
    viva_parse_config config;
    uint8_t pick = viva_request_fuzz_byte(input);
    memset(&config, 0, sizeof config);
    config.start_set = (pick & 1) != 0 ? (uint8_t)(pick | 1) : 0;
    config.start_day = days[(pick >> 1) % DAYS];
    if ((pick & 0xF0) == 0xF0) config.start_day = (int32_t)(uint32_t)viva_request_fuzz_u64(input);
    config.terminal_count = viva_request_fuzz_byte(input);
    return config;
}

viva_arg fuzz_arg(fuzz_input *input) {
    viva_arg arg;
    memset(&arg, 0, sizeof arg);
    arg.now_utc = fuzz_moment(input, BENCH_WINTER_NOW);
    arg.from_utc = fuzz_moment(input, BENCH_WINTER_FROM);
    arg.to_utc = fuzz_moment(input, arg.from_utc > 0 && arg.from_utc < INT64_MAX / 2 ? arg.from_utc : 0);
    arg.mark_utc = (int64_t)viva_request_fuzz_u64(input);
    arg.pass_to_utc = (int64_t)viva_request_fuzz_u64(input);
    arg.wallet = wallets[viva_request_fuzz_byte(input) % WALLETS];
    arg.page = pages[viva_request_fuzz_byte(input) % PAGES];
    arg.flags = viva_request_fuzz_byte(input);
    if ((arg.flags & 0x40) != 0) arg.wallet = viva_request_fuzz_u64(input);
    return arg;
}

outcall_go fuzz_go(fuzz_input *input) {
    uint8_t pick = viva_request_fuzz_byte(input);
    uint16_t operation = pick == RAW ? viva_request_fuzz_u16(input) : (uint16_t)(pick % OPERATIONS);
    viva_arg arg = fuzz_arg(input);
    outcall_go outgoing = viva_request_bench_go_of(operation, &arg);
    uint8_t service = viva_request_fuzz_byte(input);
    if ((service & 0xF0) == 0xF0) outgoing.service = service & 0x0F;
    outgoing.budget_ms = budgets[viva_request_fuzz_byte(input) % BUDGETS];
    outgoing.starts = viva_request_fuzz_byte(input);
    if ((service & 0x0F) == 0x0F) {
        outgoing.start_by_us = (int64_t)viva_request_fuzz_u64(input);
        outgoing.deadline_us = (int64_t)viva_request_fuzz_u64(input);
    }
    return outgoing;
}

outcall_go fuzz_stored_go(fuzz_input *input) {
    outcall_go outgoing = fuzz_go(input);
    if ((viva_request_fuzz_byte(input) & 1) != 0) memset(outgoing.arg, 0xFF, sizeof outgoing.arg);
    outgoing.call = (uint32_t)viva_request_fuzz_u64(input);
    if (outgoing.budget_ms > OUTCALL_BUDGET_MAX_MS) outgoing.budget_ms = OUTCALL_BUDGET_MAX_MS;
    return outgoing;
}
