#include "systems/money/books/bankbook/tests/bankbook_bench.h"

#include <string.h>

#include "systems/money/books/bankbook/tests/bankbook_direct.h"

enum {
    AREA_BYTES = 262144,
    STEP_BYTES = 131072,
    JOURNAL_BYTES = 16777216,
    SCRATCH_BYTES = 8192,
    START_DAY = 20759,
    DAY_SECONDS = 86400
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[SCRATCH_BYTES];
static bankbook_state instance_state;
static bankbook_state image;
static evtest_kit kit;
static direct_sink sink;
static bool direct_mode;
static int64_t request_time_us;
static uint64_t last_cause;

static const ev_instance instances[] = {
    {.module = &bankbook_module, .state = &instance_state, .state_bytes = sizeof instance_state},
};

static const ev_subsystem subsystem = {.name = "books", .catalog = &books_catalog, .instances = instances,
                                       .instance_count = 1};

static const ev_kind_ref inputs[] = {
    {BOOKS_SET_ACCOUNT, &books_set_account_entry},
    {BOOKS_SUBMIT_STATEMENT, &books_submit_statement_entry},
    {BOOKS_SUBMIT_LINES, &books_submit_lines_entry},
};

static void bench_reset(bool direct) {
    direct_mode = direct;
    request_time_us = (int64_t)START_DAY * DAY_SECONDS * BENCH_MICROS;
    memset(&image, 0, sizeof image);
    sink.reserves = 0;
    sink.commits = 0;
    bankbook_direct_reset();
}

bool bankbook_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .module = "books.bankbook", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    bench_reset(false);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool bankbook_bench_open_direct(void) {
    bench_reset(true);
    return true;
}

bool bankbook_bench_direct(void) {
    return direct_mode;
}

evtest_kit *bankbook_bench_kit(void) {
    return &kit;
}

const bankbook_book *bench_book(void) {
    return direct_mode ? bankbook_direct_book() : &instance_state.book;
}

bankbook_book *bankbook_bench_image(void) {
    return &image.book;
}

bool bankbook_bench_preset_image(void) {
    if (direct_mode) {
        memcpy(bankbook_direct_book(), &image.book, sizeof image.book);
        return true;
    }
    return evtest_kit_preset(&kit, "books.book", &image.book, sizeof image.book) == EVTEST_OK;
}

void bankbook_bench_at(int64_t time_us) {
    request_time_us = time_us;
}

int64_t bankbook_bench_time(void) {
    return request_time_us;
}

static evtest_rc bench_direct_step(const bench_record *record) {
    bankbook_direct_handle(record, request_time_us, &sink);
    for (uint32_t index = 0; index < sink.commits && index < BENCH_RECORDS; index++) {
        if (!bankbook_direct_fold(&sink.record[index], request_time_us)) return EVTEST_OUTPUT;
    }
    return EVTEST_OK;
}

evtest_rc bankbook_bench_send(const bench_record *record) {
    evtest_event event = {.kind = record->kind, .len = record->length, .payload = record->bytes,
                          .time_us = request_time_us, .stored = true};
    if (direct_mode) return bench_direct_step(record);
    last_cause = evtest_next_seq(&kit.bench);
    return evtest_kit_step(&kit, &event);
}

evtest_rc bankbook_bench_fold(const bench_record *record, bool stored) {
    evtest_event event = {.kind = record->kind, .len = record->length, .payload = record->bytes,
                          .time_us = request_time_us, .stored = stored};
    if (direct_mode) return bankbook_direct_fold(record, request_time_us) ? EVTEST_OK : EVTEST_ARG;
    return evtest_kit_fold(&kit, &event);
}

uint32_t bankbook_bench_outputs(void) {
    return direct_mode ? sink.commits : evtest_output_count(&kit.bench);
}

bool bankbook_bench_output_at(uint32_t index, bench_record *record) {
    ev_head head;
    const unsigned char *payload = NULL;
    record->kind = EV_NO_KIND;
    record->length = 0;
    if (index >= bankbook_bench_outputs() || index >= BENCH_RECORDS) return false;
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

uint16_t bankbook_bench_kind(uint32_t index) {
    static bench_record record;
    return bankbook_bench_output_at(index, &record) ? record.kind : EV_NO_KIND;
}

uint32_t bankbook_bench_count_of(uint16_t kind) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < bankbook_bench_outputs(); index++) {
        if (bankbook_bench_kind(index) == kind) count++;
    }
    return count;
}

bool bench_last_of(uint16_t kind, bench_record *record) {
    for (uint32_t index = bankbook_bench_outputs(); index > 0u; index--) {
        if (bankbook_bench_kind(index - 1u) == kind) return bankbook_bench_output_at(index - 1u, record);
    }
    record->kind = EV_NO_KIND;
    record->length = 0;
    return false;
}

bool bankbook_bench_caused_by_the_request(void) {
    return evtest_outputs_caused_by(&kit.bench, last_cause, request_time_us);
}
