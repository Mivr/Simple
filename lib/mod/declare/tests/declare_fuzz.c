#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/declare/tests/declare_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { PRELUDE_MAX = 4, PRELUDE_BYTES = 8, OP_BYTES = 6, OPS_MAX = 10, SETS = 8, PICKS = 8, DELIVER_EVERY = 2 };

typedef struct {
    uint8_t row_kind;
    uint16_t row;
} fuzz_row;

static const bench_set sets[SETS] = {BENCH_SMALL, BENCH_SMALL, BENCH_MANY, BENCH_FRONT, BENCH_FRONT, BENCH_BAD, BENCH_MANY,
                                     BENCH_HUGE};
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

static void check_flags(const declare_wait *wait) {
    require(wait->sent <= 1u && wait->current <= 1u && wait->fresh <= 1u && wait->refused <= 1u);
    require(wait->seen <= 1u && wait->accepted <= 1u && wait->left_s <= DECLARE_WAIT_S);
}

static void check_wait(const declare_wait *wait) {
    check_flags(wait);
    require(wait->current == 0u || wait->sent == 1u);
    require(wait->accepted == 0u || wait->sent == 1u);
    require(wait->seen == 0u || wait->sent == 1u);
    require(wait->sent == 1u || (wait->seq == 0u && wait->current == 0u));
}

static void check_state(void) {
    for (uint32_t place = 0; place < DECLARE_PLACES; place++) check_wait(&bench_progress()->rows[place]);
}

static void check_refold(void) {
    memcpy(&snapshot, bench_progress(), sizeof snapshot);
    require(evtest_kit_refold(bench_kit()) == EVTEST_OK);
    require(memcmp(&snapshot, bench_progress(), sizeof snapshot) == 0);
    require(!evtest_kit_spoiled(bench_kit()));
}

static bool own_valid(void) {
    const call_address own = bench_progress()->own;
    return own.system >= 1u && own.system <= 16u && own.slot >= 1u && own.slot <= 5u;
}

static bool mine(call_address address) {
    const call_address own = bench_progress()->own;
    return own_valid() && address.system == own.system && address.slot == own.slot;
}

static void remember(void) {
    memcpy(&prior, bench_progress(), sizeof prior);
}

static uint32_t place_of(uint8_t row_kind, uint16_t row) {
    const declare_wait *wait = bench_wait(row_kind, row);
    return wait == NULL ? DECLARE_PLACES : (uint32_t)(wait - bench_progress()->rows);
}

static void require_only(uint32_t place) {
    for (uint32_t index = 0; index < DECLARE_PLACES; index++) {
        if (index != place) require(memcmp(&prior.rows[index], &bench_progress()->rows[index], sizeof prior.rows[index]) == 0);
    }
    require(memcmp(&prior, bench_progress(), offsetof(declare_progress, rows)) == 0);
}

static void expect_row_folded(const declare_row *row) {
    uint32_t place = place_of(row->row_kind, row->row);
    const declare_wait *now = place < DECLARE_PLACES ? &bench_progress()->rows[place] : NULL;
    if (now == NULL || !mine(row->address)) {
        require_only(DECLARE_PLACES);
        return;
    }
    require_only(place);
    require(now->sent == 1u && now->current == 1u && now->fresh == 1u && now->left_s == DECLARE_WAIT_S);
    require(now->refused == 0u && now->seen == 0u && now->accepted == 0u && now->seq != 0u);
    require(memcmp(now->hash, row->hash, DECLARE_HASH_BYTES) == 0);
}

static bool verdict_applies(const endpoints_verdict *verdict, const declare_wait *was) {
    if (was == NULL || !mine(verdict->address) || was->sent != 1u) return false;
    return memcmp(was->hash, verdict->hash, DECLARE_HASH_BYTES) == 0;
}

static void expect_verdict_folded(const endpoints_verdict *verdict) {
    uint32_t place = place_of(verdict->row_kind, verdict->row);
    const declare_wait *was = place < DECLARE_PLACES ? &prior.rows[place] : NULL;
    const declare_wait *now = place < DECLARE_PLACES ? &bench_progress()->rows[place] : NULL;
    if (!verdict_applies(verdict, was)) {
        require_only(DECLARE_PLACES);
        return;
    }
    require_only(place);
    require(now->seen == 1u && now->accepted == (verdict->verdict == ENDPOINTS_ACCEPTED ? 1u : 0u));
    require(now->current == was->current && now->fresh == was->fresh && now->left_s == was->left_s && now->seq == was->seq);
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
    remember();
    require(bench_fold_stored(BENCH_VERDICT, &verdict, sizeof verdict) == EVTEST_OK);
    expect_verdict_folded(&verdict);
}

static void fold_row(const uint8_t *bytes) {
    declare_row row;
    memset(&row, 0, sizeof row);
    row.address = bytes[3] % 2u == 0u ? bench_progress()->own : (call_address){(uint16_t)bytes[4], (uint16_t)bytes[5]};
    row.row_kind = kinds[bytes[1] % PICKS];
    row.row = rows[bytes[2] % (PICKS + 5)];
    memset(row.hash, bytes[4], sizeof row.hash);
    remember();
    require(bench_routed_row(&row) == EVTEST_OK);
    expect_row_folded(&row);
}

static void expect_refusal_folded(uint64_t origin_seq) {
    for (uint32_t place = 0; place < DECLARE_PLACES; place++) {
        const declare_wait *was = &prior.rows[place];
        const declare_wait *now = &bench_progress()->rows[place];
        bool marked = origin_seq != 0u && was->current == 1u && was->seen == 0u && was->seq == origin_seq;
        require(now->refused == (marked ? 1u : was->refused));
        require(now->current == was->current && now->seen == was->seen && now->left_s == was->left_s && now->seq == was->seq);
    }
}

static void fold_refusal(const uint8_t *bytes) {
    const declare_wait *wait = bench_wait(kinds[bytes[1] % PICKS], rows[bytes[2] % (PICKS + 5)]);
    uint64_t seq = wait != NULL && bytes[3] % 3u != 0u ? wait->seq : (bytes[3] % 2u == 0u ? UINT64_MAX : bytes[4]);
    remember();
    require(bench_refused(seq, bytes[5]) == EVTEST_OK);
    expect_refusal_folded(seq);
}

static void check_started(void) {
    for (uint32_t place = 0; place < DECLARE_PLACES; place++) {
        const declare_wait *wait = &bench_progress()->rows[place];
        if (wait->current == 1u) continue;
        require(wait->seen == 0u && wait->refused == 0u && wait->left_s == 0u && wait->seq == 0u && wait->fresh == 0u);
    }
}

static void start_op(uint64_t *starts) {
    if (bench_start(++*starts) == EVTEST_OK) check_started();
}

static fuzz_row row_of_place(uint32_t place) {
    const uint32_t bases[] = {0, 0, 160, 184, 376, 377};
    uint8_t kind = DECLARE_ENDPOINT;
    while (kind > DECLARE_TOOL && place < bases[kind]) kind--;
    return (fuzz_row){kind, (uint16_t)(place - bases[kind])};
}

static void settle_op(const uint8_t *bytes) {
    for (uint32_t place = 0; place < DECLARE_PLACES; place++) {
        const declare_wait *wait = &bench_progress()->rows[place];
        const fuzz_row place_row = row_of_place(place);
        endpoints_verdict verdict;
        if (wait->sent != 1u || place % 2u != bytes[2] % 2u) continue;
        memset(&verdict, 0, sizeof verdict);
        verdict.address = bench_progress()->own;
        verdict.verdict = (uint8_t)(bytes[1] % 7u);
        verdict.row_kind = place_row.row_kind;
        verdict.row = place_row.row;
        memcpy(verdict.hash, wait->hash, DECLARE_HASH_BYTES);
        require(bench_fold_stored(BENCH_VERDICT, &verdict, sizeof verdict) == EVTEST_OK);
    }
}

static void run_op(const uint8_t *bytes, uint64_t *starts) {
    bench_refuse(bytes[5] % 9u == 8u);
    switch (bytes[0] % 7u) {
    case 0: (void)bench_tick(counts[bytes[1] % (sizeof counts / sizeof counts[0])], bench_time() + BENCH_SECOND); break;
    case 1: fold_verdict(bytes); break;
    case 2: fold_row(bytes); break;
    case 3: fold_refusal(bytes); break;
    case 4: start_op(starts); break;
    case 5: (void)bench_tick(0, bench_time() + (int64_t)(bytes[1] % 4u) * BENCH_SECOND); break;
    default: settle_op(bytes); break;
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

static bool sent_in_step(uint32_t place) {
    declare_row row;
    for (uint32_t nth = 0; nth < bench_sent(); nth++) {
        if (bench_sent_row(nth, &row, NULL) && place_of(row.row_kind, row.row) == place) return true;
    }
    return false;
}

static uint32_t counted_down(uint32_t left_s, uint32_t missed) {
    uint64_t passed = 1u + (uint64_t)missed;
    return (uint64_t)left_s > passed ? (uint32_t)((uint64_t)left_s - passed) : 0u;
}

static void check_waited(const declare_wait *was, const declare_wait *now, uint32_t missed) {
    require(now->current == was->current && now->seen == was->seen && now->accepted == was->accepted);
    if (was->current == 0u) return;
    if (was->fresh == 1u) require(now->fresh == 0u && now->left_s == was->left_s);
    else require(now->left_s == counted_down(was->left_s, missed));
}

static void check_tick_folded(uint32_t missed) {
    for (uint32_t place = 0; place < DECLARE_PLACES; place++) {
        const declare_wait *now = &bench_progress()->rows[place];
        if (!sent_in_step(place)) {
            check_waited(&prior.rows[place], now, missed);
            continue;
        }
        require(now->current == 1u && now->fresh == 1u && now->left_s == DECLARE_WAIT_S && now->seen == 0u);
    }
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
    if (!starting) check_tick_folded(tick.missed);
}

static bool delivers(const uint8_t *data, size_t size) {
    uint32_t mixed = mix_start;
    for (size_t place = 0; place < size; place++) mixed = (mixed ^ data[place]) * mix_prime;
    return mixed % DELIVER_EVERY == 0u;
}

static void run_case(const uint8_t *data, size_t size) {
    size_t offset = 2;
    uint64_t starts = 1;
    require(bench_open(sets[data[0] % SETS], owns[data[1] % PICKS]));
    if (data[1] % 4u == 0u) require(bench_start(starts) == EVTEST_OK);
    run_prelude(data, size, &offset);
    for (uint32_t round = 0; round < OPS_MAX && offset + OP_BYTES <= size && data[offset] < 220u; round++) {
        run_op(data + offset, &starts);
        offset += OP_BYTES;
    }
    if (offset + OP_BYTES <= size && delivers(data, size)) deliver(data + offset, data[offset] % 4u == 3u);
    if (delivers(data, size) || size % 4u == 0u) check_refold();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 2u) return 0;
    run_case(data, size);
    return 0;
}
