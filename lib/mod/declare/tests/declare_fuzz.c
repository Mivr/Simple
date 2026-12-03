#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/declare/tests/declare_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { PRELUDE_MAX = 6, PRELUDE_BYTES = 8, OP_BYTES = 6, OPS_MAX = 20, SETS = 5, PICKS = 8, DELIVER_EVERY = 2 };

typedef struct {
    uint8_t row_kind;
    uint16_t row;
} fuzz_row;

static const uint32_t mix_prime = 16777619u;
static const uint32_t mix_start = 2166136261u;
static const call_address owns[PICKS] = {{BENCH_SYSTEM, BENCH_SLOT}, {BENCH_SYSTEM, BENCH_SLOT}, {BENCH_SYSTEM, BENCH_SLOT},
                                         {1, 1}, {16, 5}, {0, 0}, {17, 1}, {1, 6}};
static const uint8_t kinds[PICKS] = {0, 1, 2, 3, 4, 5, 6, UINT8_MAX};
static const uint16_t rows[PICKS + 5] = {0, 1, 2, 7, 8, 19, 23, 24, 159, 160, 191, 192, UINT16_MAX};
static const uint32_t counts[] = {0, 1, 2, 58, 59, 60, 61, 3600, UINT32_MAX};
static declare_progress prior;
static declare_progress snapshot;
static fuzz_row expected[DECLARE_SEND_MAX];
static bool opened;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t table_rows(const declare_table *table, uint8_t row_kind) {
    const uint32_t have[] = {0, table->tool_count, table->family_count, table->action_count, table->server != NULL ? 1u : 0u,
                             table->endpoint_count};
    const uint32_t caps[] = {0, ENDPOINTS_TOOLS_MAX, ENDPOINTS_FAMILIES_MAX, ENDPOINTS_ACTIONS_MAX, 1, ENDPOINTS_ROWS_MAX};
    return have[row_kind] < caps[row_kind] ? have[row_kind] : caps[row_kind];
}

static bool model_owed(const declare_wait *wait, bool starting, uint32_t missed) {
    if (starting || wait->current == 0u) return true;
    if (wait->seen != 0u) return false;
    if (wait->refused != 0u) return true;
    return wait->fresh == 0u && (uint64_t)wait->left_s <= 1u + (uint64_t)missed;
}

static bool model_sends(uint8_t row_kind, uint16_t row, bool starting, uint32_t missed) {
    static bench_wire wire;
    const declare_wait *wait = bench_wait(row_kind, row);
    if (!bench_expected(row_kind, row, &wire)) return false;
    if (wait->accepted == 1u && memcmp(wait->hash, wire.hash, DECLARE_HASH_BYTES) == 0) return false;
    return wait->accepted == 1u || model_owed(wait, starting, missed);
}

static uint32_t model(bool starting, uint32_t missed) {
    const call_address own = bench_progress()->own;
    uint32_t found = 0;
    if (own.system < 1u || own.system > 16u || own.slot < 1u || own.slot > 5u) return 0;
    for (uint8_t kind = DECLARE_TOOL; kind <= DECLARE_ENDPOINT; kind++) {
        uint32_t count = table_rows(bench_table(bench_current()), kind);
        for (uint32_t row = 0; row < count && found < DECLARE_SEND_MAX; row++) {
            if (!model_sends(kind, (uint16_t)row, starting, missed)) continue;
            expected[found++] = (fuzz_row){kind, (uint16_t)row};
        }
    }
    return found;
}

static void check_outputs(uint32_t want) {
    declare_row sent;
    require(bench_sent() == want && bench_outputs() == want);
    for (uint32_t nth = 0; nth < want; nth++) {
        require(bench_sent_row(nth, &sent, NULL));
        require(bench_row_matches(nth, expected[nth].row_kind, expected[nth].row));
    }
}

static void check_state(void) {
    const declare_progress *state = bench_progress();
    for (uint32_t place = 0; place < DECLARE_PLACES; place++) {
        const declare_wait *wait = &state->rows[place];
        require(wait->sent <= 1u && wait->current <= 1u && wait->fresh <= 1u && wait->refused <= 1u);
        require(wait->seen <= 1u && wait->accepted <= 1u && wait->left_s <= DECLARE_WAIT_S);
        require(wait->current == 0u || wait->sent == 1u);
        require(wait->accepted == 0u || (wait->sent == 1u && wait->seen == 1u));
        require(wait->sent == 1u || (wait->seq == 0u && wait->current == 0u));
    }
}

static void check_refold(void) {
    memcpy(&snapshot, bench_progress(), sizeof snapshot);
    require(evtest_kit_refold(bench_kit()) == EVTEST_OK);
    require(memcmp(&snapshot, bench_progress(), sizeof snapshot) == 0);
    require(!evtest_kit_spoiled(bench_kit()));
}

static void fold_verdict(const uint8_t *bytes) {
    endpoints_verdict verdict;
    const declare_wait *wait = bench_wait(kinds[bytes[1] % PICKS], rows[bytes[2] % (PICKS + 5)]);
    memset(&verdict, 0, sizeof verdict);
    verdict.address = bytes[5] % 5u == 4u ? (call_address){UINT16_MAX, UINT16_MAX} : bench_progress()->own;
    verdict.row_kind = kinds[bytes[1] % PICKS];
    verdict.row = rows[bytes[2] % (PICKS + 5)];
    verdict.verdict = bytes[3] % 3u == 0u ? bytes[4] : (uint8_t)(bytes[4] % 7u);
    verdict.generation = bytes[5] % 2u == 0u ? UINT32_MAX : 0u;
    if (wait != NULL && bytes[5] % 4u != 3u) memcpy(verdict.hash, wait->hash, DECLARE_HASH_BYTES);
    else memset(verdict.hash, bytes[4], sizeof verdict.hash);
    require(bench_fold_stored(BENCH_VERDICT, &verdict, sizeof verdict) == EVTEST_OK);
}

static void fold_row(const uint8_t *bytes) {
    declare_row row;
    memset(&row, 0, sizeof row);
    row.address = bytes[3] % 2u == 0u ? bench_progress()->own : (call_address){(uint16_t)bytes[4], (uint16_t)bytes[5]};
    row.row_kind = kinds[bytes[1] % PICKS];
    row.row = rows[bytes[2] % (PICKS + 5)];
    memset(row.hash, bytes[4], sizeof row.hash);
    require(bench_routed_row(&row) == EVTEST_OK);
}

static void fold_refusal(const uint8_t *bytes) {
    const declare_wait *wait = bench_wait(kinds[bytes[1] % PICKS], rows[bytes[2] % (PICKS + 5)]);
    uint64_t seq = wait != NULL && bytes[3] % 3u != 0u ? wait->seq : (bytes[3] % 2u == 0u ? UINT64_MAX : bytes[4]);
    require(bench_refused(seq, bytes[5]) == EVTEST_OK);
}

static void run_op(const uint8_t *bytes, uint64_t *starts) {
    bench_refuse(bytes[5] % 9u == 8u);
    switch (bytes[0] % 7u) {
    case 0: (void)bench_tick(counts[bytes[1] % (sizeof counts / sizeof counts[0])], bench_time() + BENCH_SECOND); break;
    case 1: fold_verdict(bytes); break;
    case 2: fold_row(bytes); break;
    case 3: fold_refusal(bytes); break;
    case 4: (void)bench_start(++*starts); break;
    case 5: (void)bench_tick(0, bench_time() + (int64_t)(bytes[1] % 4u) * BENCH_SECOND); break;
    default: fold_verdict(bytes); break;
    }
    bench_refuse(false);
    check_state();
}

static void run_prelude(const uint8_t *data, size_t size, size_t *offset) {
    for (uint32_t record = 0; record < PRELUDE_MAX && *offset + PRELUDE_BYTES <= size && data[*offset] < 160u; record++) {
        if (data[*offset + 1u] % 2u == 0u) fold_verdict(data + *offset);
        else fold_row(data + *offset);
        *offset += PRELUDE_BYTES;
    }
    check_state();
}

static void deliver(const uint8_t *bytes, bool starting) {
    clock_tick tick = {counts[bytes[1] % (sizeof counts / sizeof counts[0])], 0};
    ev_started started = {UINT64_MAX};
    evtest_event event = {.kind = starting ? EV_KIND_STARTED : BENCH_TICK, .len = starting ? sizeof started : sizeof tick,
                          .payload = starting ? (const void *)&started : (const void *)&tick, .time_us = bench_time(),
                          .stored = false};
    uint32_t want = model(starting, starting ? 0u : tick.missed);
    memcpy(&prior, bench_progress(), sizeof prior);
    require(evtest_kit_deliver(bench_kit(), &event) == EVTEST_OK);
    check_outputs(want);
    require(evtest_kit_fold_delivery(bench_kit(), &event) == EVTEST_OK);
    check_state();
}

static bool delivers(const uint8_t *data, size_t size) {
    uint32_t mixed = mix_start;
    for (size_t place = 0; place < size; place++) mixed = (mixed ^ data[place]) * mix_prime;
    return mixed % DELIVER_EVERY == 0u;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t offset = 2;
    uint64_t starts = 1;
    if (size < offset) return 0;
    require(bench_open((bench_set)(1 + data[0] % SETS), owns[data[1] % PICKS]));
    opened = true;
    if (data[1] % 2u == 0u) require(bench_start(starts) == EVTEST_OK);
    run_prelude(data, size, &offset);
    for (uint32_t round = 0; round < OPS_MAX && offset + OP_BYTES <= size && data[offset] < 220u; round++) {
        run_op(data + offset, &starts);
        offset += OP_BYTES;
    }
    if (offset + OP_BYTES <= size && delivers(data, size)) deliver(data + offset, data[offset] % 4u == 3u);
    check_refold();
    return opened ? 0 : 1;
}
