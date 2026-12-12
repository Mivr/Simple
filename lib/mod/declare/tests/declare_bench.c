#include "lib/mod/declare/tests/declare_bench.h"

#include <stddef.h>
#include <string.h>

#include "lib/mod/declare/src/declare_glue.h"
#include "lib/mod/declare/tests/declare_fixture.h"

enum { AREA_BYTES = 524288, JOURNAL_BYTES = 4194304, STEP_BYTES = 524288 };

const int64_t declare_bench_t0 = 1767225600000000;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(declare_scratch)];
static declare_state state;
static declare_state initial;
static evtest_kit kit;
static int64_t now_us;
static bool opened;
static bench_set current_set;

static const ev_entry *const bench_entries[] = {&clock_tick_entry, &declare_row_entry, &endpoints_verdict_entry,
                                                &clock_wake_entry};
static const ev_catalog *const bench_libraries[] = {&clock_library, &declare_library, &endpoints_library};

static const ev_catalog bench_catalog = {
    .name = "bench.front", .scope = 1, .entries = bench_entries,
    .entry_count = sizeof bench_entries / sizeof bench_entries[0], .libraries = bench_libraries,
    .library_count = sizeof bench_libraries / sizeof bench_libraries[0]};

static const ev_instance bench_instances[] = {
    {.module = &declare_module, .state = &state, .initial = &initial, .state_bytes = sizeof state},
    {.module = &fixture_table_module},
    {.module = &declare_fixture_refuser_module},
};

static const ev_subsystem bench_subsystem = {
    .name = "front", .catalog = &bench_catalog, .instances = bench_instances,
    .instance_count = sizeof bench_instances / sizeof bench_instances[0]};

static const ev_kind_ref bench_inputs[] = {{BENCH_TICK, &clock_tick_entry}};

static unsigned char need_wire[DECLARE_WIRE_MAX];

uint32_t declare_bench_need(void) {
    declare_need_scan scan = {.table = evtest_state(&kit.bench, "declare.table", NULL), .progress = bench_progress(),
                              .wire = need_wire, .missed = 0, .fold = DECLARE_FOLD_NONE};
    return scan.table == NULL || scan.progress == NULL ? 0u : declare_need(&scan);
}

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    evtest_need judged = {.seconds = declare_bench_need(), .data_time = false};
    (void)bench;
    (void)context;
    (void)time_known;
    return judged;
}

static const evtest_need_config need_config = {.need = bench_need, .wake_selector = "declare.progress",
                                               .wake_offset = offsetof(declare_progress, wake_s),
                                               .tick_kind = BENCH_TICK, .wake_kind = BENCH_WAKE};

call_address bench_own(void) {
    return (call_address){BENCH_SYSTEM, BENCH_SLOT};
}

static void fill_initial(bench_set set, call_address own) {
    memset(&initial, 0, sizeof initial);
    initial.table = *declare_bench_table(set);
    initial.progress.own = own;
}

static bool open_new(void) {
    evtest_config config = {.system_name = "bench", .subsystem = &bench_subsystem, .module = "declare.rows",
                            .area = area, .area_bytes = sizeof area, .scratch = scratch,
                            .scratch_bytes = sizeof scratch, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0],
                               .need = &need_config};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool declare_bench_open(bench_set set, call_address own) {
    fill_initial(set, own);
    current_set = set;
    declare_fixture_refuse(false);
    fixture_answer(FIXTURE_SILENT);
    now_us = declare_bench_t0;
    if (!opened || evtest_kit_spoiled(&kit)) {
        opened = open_new();
        return opened;
    }
    kit.journal_used = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *declare_bench_kit(void) {
    return &kit;
}

const declare_progress *bench_progress(void) {
    return evtest_state(&kit.bench, "declare.progress", NULL);
}

static uint32_t place_of(uint8_t row_kind, uint16_t row) {
    const uint32_t bases[] = {0, 0, 160, 184, 376, 377};
    const uint32_t caps[] = {0, ENDPOINTS_TOOLS_MAX, ENDPOINTS_FAMILIES_MAX, ENDPOINTS_ACTIONS_MAX, 1, ENDPOINTS_ROWS_MAX};
    if (row_kind < DECLARE_TOOL || row_kind > DECLARE_ENDPOINT || row >= caps[row_kind]) return DECLARE_PLACES;
    return bases[row_kind] + row;
}

const declare_wait *bench_wait(uint8_t row_kind, uint16_t row) {
    uint32_t place = place_of(row_kind, row);
    return place < DECLARE_PLACES ? &bench_progress()->rows[place] : NULL;
}

void bench_refuse(bool refusing) {
    declare_fixture_refuse(refusing);
}

int64_t bench_time(void) {
    return now_us;
}

evtest_rc declare_bench_start(uint64_t starts) {
    return evtest_kit_start(&kit, starts, now_us);
}

evtest_rc declare_bench_tick(uint32_t missed, int64_t time_us) {
    clock_tick tick = {.missed = missed, .reserved = 0};
    evtest_event event = {.kind = BENCH_TICK, .len = sizeof tick, .payload = &tick, .time_us = time_us, .stored = false};
    now_us = time_us;
    return evtest_kit_step(&kit, &event);
}

evtest_rc declare_bench_ticks(uint32_t count) {
    for (uint32_t tick = 0; tick < count; tick++) {
        evtest_rc result = declare_bench_tick(0, now_us + BENCH_SECOND);
        if (result != EVTEST_OK || bench_sent() > 0u) return result;
    }
    return EVTEST_OK;
}

evtest_rc declare_bench_fold(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = now_us, .stored = false};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc declare_bench_fold_stored(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = now_us, .stored = true};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc declare_bench_refused(uint64_t origin_seq, uint8_t reason) {
    ev_step_refused refused;
    evtest_event event = {.kind = EV_KIND_STEP_REFUSED, .len = sizeof refused, .payload = &refused, .time_us = now_us,
                          .stored = true};
    memset(&refused, 0, sizeof refused);
    refused.origin_seq = origin_seq;
    refused.reason = reason;
    refused.origin_system = BENCH_SYSTEM;
    return evtest_kit_fold(&kit, &event);
}

evtest_rc declare_bench_refused_handled(uint64_t origin_seq, uint8_t reason) {
    ev_step_refused refused;
    evtest_event event = {.kind = EV_KIND_STEP_REFUSED, .len = sizeof refused, .payload = &refused, .time_us = now_us,
                          .stored = true};
    memset(&refused, 0, sizeof refused);
    refused.origin_seq = origin_seq;
    refused.reason = reason;
    refused.origin_system = BENCH_SYSTEM;
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc bench_verdict_for(const declare_row *row, uint8_t verdict) {
    endpoints_verdict answer;
    memset(&answer, 0, sizeof answer);
    answer.address = row->address;
    answer.row_kind = row->row_kind;
    answer.verdict = verdict;
    answer.row = row->row;
    answer.generation = 1;
    memcpy(answer.hash, row->hash, DECLARE_HASH_BYTES);
    return declare_bench_fold_stored(BENCH_VERDICT, &answer, sizeof answer);
}

evtest_rc bench_verdict(uint8_t row_kind, uint16_t row, uint8_t verdict) {
    const declare_wait *wait = bench_wait(row_kind, row);
    declare_row sent;
    memset(&sent, 0, sizeof sent);
    sent.address = bench_progress()->own;
    sent.row_kind = row_kind;
    sent.row = row;
    if (wait != NULL) memcpy(sent.hash, wait->hash, DECLARE_HASH_BYTES);
    return bench_verdict_for(&sent, verdict);
}

evtest_rc bench_routed_row(const declare_row *row) {
    unsigned char payload[sizeof *row + BENCH_ROUTED_TAIL];
    declare_row copy = *row;
    memset(payload, 0, sizeof payload);
    copy.wire_bytes = BENCH_ROUTED_TAIL;
    memcpy(payload, &copy, sizeof copy);
    return declare_bench_fold_stored(BENCH_ROW, payload, sizeof payload);
}

uint32_t declare_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint32_t bench_sent(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < declare_bench_outputs(); index++) {
        ev_head head;
        if (evtest_output(&kit.bench, index, &head, NULL) && head.kind == BENCH_ROW) count++;
    }
    return count;
}

static bool nth_output(uint32_t nth, ev_head *head, const unsigned char **payload) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < declare_bench_outputs(); index++) {
        if (!evtest_output(&kit.bench, index, head, payload) || head->kind != BENCH_ROW) continue;
        if (seen == nth) return true;
        seen++;
    }
    return false;
}

bool bench_sent_row(uint32_t nth, declare_row *row, uint64_t *seq) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!nth_output(nth, &head, &payload) || payload == NULL || head.len < sizeof *row) return false;
    memcpy(row, payload, sizeof *row);
    if (seq != NULL) *seq = head.seq;
    return true;
}

bool bench_sent_wire(uint32_t nth, const unsigned char **wire, uint32_t *bytes) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!nth_output(nth, &head, &payload) || payload == NULL || head.len < DECLARE_ROW_BYTES) return false;
    *wire = payload + DECLARE_ROW_BYTES;
    *bytes = head.len - DECLARE_ROW_BYTES;
    return true;
}

bool bench_row_is(uint32_t nth, uint8_t row_kind, uint16_t row) {
    declare_row sent;
    return bench_sent_row(nth, &sent, NULL) && sent.row_kind == row_kind && sent.row == row;
}

bool bench_same_progress(const declare_progress *before) {
    return memcmp(before, bench_progress(), sizeof *before) == 0;
}

uint32_t bench_waiting(void) {
    uint32_t count = 0;
    for (uint32_t place = 0; place < DECLARE_PLACES; place++) {
        const declare_wait *wait = &bench_progress()->rows[place];
        if (wait->current == 1u && wait->seen == 0u) count++;
    }
    return count;
}

bool bench_begin(bench_set set) {
    return declare_bench_open(set, bench_own()) && declare_bench_start(1) == EVTEST_OK;
}

bool bench_silent(uint32_t count) {
    for (uint32_t tick = 0; tick < count; tick++) {
        if (declare_bench_tick(0, now_us + BENCH_SECOND) != EVTEST_OK || declare_bench_outputs() > 0u) return false;
    }
    return true;
}

bool bench_expected(uint8_t row_kind, uint16_t row, bench_wire *wire) {
    declare_ref ref = {.row_kind = row_kind, .reserved = 0, .row = row};
    wire->bytes = declare_wire_write(declare_bench_table(current_set), ref, wire->bytes_of, sizeof wire->bytes_of);
    if (wire->bytes == 0u) return false;
    declare_wire_hash(wire->bytes_of, wire->bytes, wire->hash);
    return true;
}

static bool fields_match(const declare_row *sent, const bench_wire *expected) {
    const call_address own = bench_progress()->own;
    if (sent->wire_bytes != expected->bytes || sent->reserved != 0u || sent->reserved_wire != 0u) return false;
    if (sent->address.system != own.system || sent->address.slot != own.slot) return false;
    return memcmp(sent->hash, expected->hash, DECLARE_HASH_BYTES) == 0;
}

bool bench_row_matches(uint32_t nth, uint8_t row_kind, uint16_t row) {
    declare_row sent;
    static bench_wire expected;
    const unsigned char *wire = NULL;
    uint32_t bytes = 0;
    if (!bench_sent_row(nth, &sent, NULL) || !bench_sent_wire(nth, &wire, &bytes)) return false;
    if (!bench_expected(row_kind, row, &expected) || sent.row_kind != row_kind || sent.row != row) return false;
    return fields_match(&sent, &expected) && bytes == expected.bytes && memcmp(wire, expected.bytes_of, bytes) == 0;
}

bench_set bench_current(void) {
    return current_set;
}
