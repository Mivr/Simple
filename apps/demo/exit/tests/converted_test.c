#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_convert.h"
#include "apps/demo/exit/tests/exit_crash.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"

enum { LAST_ASKS = 16, IMPORTED_RECORDS = 9, ARBITRARY_CAUSE = 77 };

static exit_states hosted;
static exit_states folded;

static const desk_ask asked = {.request = 0, .counter = 1, .amount = 5, .label_bytes = 0};
static const desk_ask rejected = {.request = 1, .counter = 0, .amount = 5, .label_bytes = 0};
static const counts_add add = {.ticket = 0, .counter = 1, .amount = 5, .label_bytes = 0};
static const desk_waiting waiting = {.request = 0, .reserved = 0};
static const desk_answer refusal = {.total = 0, .counter = 0, .request = 1, .outcome = DESK_OUTCOME_REJECTED};
static const counts_added added = {.ticket = 0, .total = 5, .counter = 1, .reserved = 0};
static const desk_answer answer = {.total = 5, .counter = 1, .request = 0, .outcome = DESK_OUTCOME_ADDED};
static rawfile_origin tally_origin;
static rawfile_origin kiosk_origin;
static exit_conv_placed placed[IMPORTED_RECORDS];

static const exit_conv_record kiosk_asks[] = {
    {DEMO_KIOSK, DESK_ASK, 0, 900, NULL, &asked, sizeof asked},
    {DEMO_KIOSK, KIOSK_FOREIGN_COUNTS_ADD, 1, 900, NULL, &add, sizeof add},
    {DEMO_KIOSK, DESK_WAITING, 1, 900, NULL, &waiting, sizeof waiting},
    {DEMO_KIOSK, DESK_ASK, 0, 800, NULL, &rejected, sizeof rejected},
    {DEMO_KIOSK, DESK_ANSWER, ARBITRARY_CAUSE, 800, NULL, &refusal, sizeof refusal},
};

static const exit_conv_record tally_steps[] = {
    {DEMO_TALLY, COUNTS_ADD, 0, 900, &tally_origin, &add, sizeof add},
    {DEMO_TALLY, COUNTS_ADDED, 1, 900, NULL, &added, sizeof added},
};

static const exit_conv_record kiosk_replies[] = {
    {DEMO_KIOSK, KIOSK_FOREIGN_COUNTS_ADDED, 0, 900, &kiosk_origin, &added, sizeof added},
    {DEMO_KIOSK, DESK_ANSWER, 6, 500, NULL, &answer, sizeof answer},
};

static uint32_t put_group(const exit_conv_record *records, uint32_t count, uint32_t first) {
    uint32_t put = 0;
    for (uint32_t index = 0; index < count && first + index < IMPORTED_RECORDS; index++) {
        put += exit_conv_put(&records[index], &placed[first + index]) ? 1u : 0u;
    }
    return exit_conv_commit() == RAWFILE_OK ? put : 0;
}

static void convert_range(ctest_t *test) {
    CHECK_EQ_I64(test, exit_conv_create(), RAWFILE_OK);
    CHECK_EQ_U64(test, put_group(kiosk_asks, 5, 0), 5);
    tally_origin = (rawfile_origin){.system = DEMO_KIOSK + 1u, .seq = placed[1].seq, .offset = placed[1].offset};
    CHECK_EQ_U64(test, put_group(tally_steps, 2, 5), 2);
    kiosk_origin = (rawfile_origin){.system = DEMO_TALLY + 1u, .seq = placed[6].seq, .offset = placed[6].offset};
    CHECK_EQ_U64(test, put_group(kiosk_replies, 2, 7), 2);
    CHECK_EQ_U64(test, exit_conv_records(), IMPORTED_RECORDS);
    CHECK_EQ_I64(test, exit_conv_end_import(), RAWFILE_OK);
}

static uint32_t imported_touched(uint32_t count, uint64_t import_end) {
    uint32_t touched = 0;
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        if (record->type == RAWFILE_RECEIVED && record->offset >= import_end && record->origin.offset < import_end) touched++;
    }
    for (uint32_t index = 0; index < exit_outlet.count && index < EXIT_DELIVERIES; index++) {
        uint32_t record = exit_find(count, exit_outlet.seen[index].system, exit_outlet.seen[index].seq);
        if (record == EXIT_NOT_FOUND || exit_records[record].offset < import_end) touched++;
    }
    return touched;
}

static void t_converted_prefix_replays(ctest_t *test) {
    static evhost_report report;
    static evreplay_report replayed;
    static exit_answer_check answers;
    uint64_t import_end;
    uint32_t count;
    exit_reset();
    convert_range(test);
    import_end = exit_conv_end();
    exit_conv_close();
    CHECK_EQ_I64(test, exit_open_app(&demo_application, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.redelivered, 0);
    CHECK_EQ_U64(test, exit_push_all(&exit_scenario[EXIT_ASKS - LAST_ASKS], LAST_ASKS), LAST_ASKS);
    CHECK_EQ_I64(test, exit_run_idle(NULL), EVHOST_IDLE);
    CHECK(test, exit_host_states(&exit_host, &hosted));
    evhost_close(&exit_host);
    CHECK_EQ_I64(test, exit_replay(&demo_application, false, &replayed), EVREPLAY_SAME);
    CHECK_EQ_U64(test, replayed.imported, IMPORTED_RECORDS);
    count = exit_walk();
    exit_fold(count, &folded);
    CHECK_EQ_U64(test, exit_states_differ(&hosted, &folded), 0);
    CHECK_EQ_U64(test, imported_touched(count, import_end), 0);
    exit_check_answers(count, &answers);
    CHECK_EQ_U64(test, answers.asks, LAST_ASKS + 2u);
    CHECK_EQ_U64(test, answers.orphans, 1);
    CHECK_EQ_U64(test, answers.not_once, 1);
    CHECK_EQ_U64(test, answers.undelivered, 2);
}

CTEST_SUITE("converted_prefix", {"converted_prefix_replays", t_converted_prefix_replays})
