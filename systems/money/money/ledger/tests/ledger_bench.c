#include "systems/money/money/ledger/tests/ledger_bench.h"

#include <string.h>

#include "systems/money/money/ledger/tests/ledger_direct.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 8388608 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static money_ledger_shared_state shared_state;
static evtest_kit kit;
static direct_sink sink;
static bool direct_mode;
static int64_t request_time_us;
static uint64_t last_cause;

static const ev_instance instances[] = {{.module = &ledger_module}};

static const ev_instance shared[] = {
    {.module = &money_ledger_shared_module, .state = &shared_state, .state_bytes = sizeof shared_state},
};

static const ev_subsystem subsystem = {.name = "money", .catalog = &money_catalog, .instances = instances,
                                       .instance_count = 1};

static const ev_kind_ref inputs[] = {
    {MONEY_LEDGER_ADD, &money_ledger_add_entry},
    {MONEY_LEDGER_VOID, &money_ledger_void_entry},
    {MONEY_LEDGER_COUNT, &money_ledger_count_entry},
};

static void bench_reset(bool direct) {
    direct_mode = direct;
    request_time_us = bench_time_of(BENCH_NIGHT + BENCH_LATER_NIGHTS);
    ledger_bench_person(BENCH_PERSON);
    memset(&sink, 0, sizeof sink);
    ledger_direct_reset();
}

bool bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .shared = shared, .shared_count = 1,
                            .module = "money.ledger", .area = area, .area_bytes = sizeof area,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0]};
    bench_reset(false);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool ledger_bench_open_direct(void) {
    bench_reset(true);
    return true;
}

bool ledger_bench_direct(void) {
    return direct_mode;
}

evtest_kit *money_ledger_bench_kit(void) {
    return &kit;
}

const money_ledger_shared_ledger *bench_ledger(void) {
    if (direct_mode) return ledger_direct_ledger();
    return evtest_state(&kit.bench, "money.ledger_shared", NULL);
}

void ledger_bench_at(int64_t time_us) {
    request_time_us = time_us;
}

int64_t bench_time_of(int32_t night) {
    return ((int64_t)night * MONEY_DAY_SECONDS + MONEY_NIGHT_START_UTC_S + 3 * BENCH_HOUR_S) * BENCH_MICROS;
}

static evtest_rc direct_step(const bench_record *record) {
    ledger_direct_handle(record, request_time_us, &sink);
    for (uint32_t index = 0; index < sink.commits && index < BENCH_RECORDS; index++) {
        if (!ledger_direct_fold(&sink.record[index], request_time_us)) return EVTEST_OUTPUT;
    }
    return EVTEST_OK;
}

evtest_rc ledger_bench_send(const bench_record *record) {
    evtest_event event = {.kind = record->kind, .len = record->length, .payload = record->bytes,
                          .time_us = request_time_us, .stored = true};
    if (direct_mode) return direct_step(record);
    last_cause = evtest_next_seq(&kit.bench);
    return evtest_kit_step(&kit, &event);
}

evtest_rc money_ledger_bench_fold(const bench_record *record, bool stored) {
    evtest_event event = {.kind = record->kind, .len = record->length, .payload = record->bytes,
                          .time_us = request_time_us, .stored = stored};
    if (direct_mode) return ledger_direct_fold(record, request_time_us) ? EVTEST_OK : EVTEST_ARG;
    return evtest_kit_fold(&kit, &event);
}

bool ledger_bench_preset(const money_ledger_shared_ledger *ledger) {
    if (direct_mode) {
        memcpy(ledger_direct_ledger(), ledger, sizeof *ledger);
        return true;
    }
    return evtest_kit_preset(&kit, "money.ledger_shared", ledger, sizeof *ledger) == EVTEST_OK;
}

uint32_t ledger_bench_outputs(void) {
    return direct_mode ? sink.commits : evtest_output_count(&kit.bench);
}

bool bench_output_at(uint32_t index, bench_record *record) {
    ev_head head;
    const unsigned char *payload = NULL;
    memset(record, 0, sizeof *record);
    if (index >= ledger_bench_outputs() || index >= BENCH_RECORDS) return false;
    if (direct_mode) {
        *record = sink.record[index];
        return true;
    }
    if (!evtest_output(&kit.bench, index, &head, &payload) || head.len > BENCH_RECORD_BYTES) return false;
    record->kind = head.kind;
    record->length = head.len;
    memcpy(record->bytes, payload, head.len);
    return true;
}

uint16_t ledger_bench_kind(uint32_t index) {
    static bench_record record;
    return bench_output_at(index, &record) ? record.kind : EV_NO_KIND;
}

bool bench_caused_by_the_request(void) {
    return evtest_outputs_caused_by(&kit.bench, last_cause, request_time_us);
}
