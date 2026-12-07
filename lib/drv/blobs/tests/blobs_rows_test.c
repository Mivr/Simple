#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/blobs/src/blobs_internal.h"
#include "lib/drv/blobs/tests/fixture.h"

enum { PART = FIXTURE_PART_BYTES, STREAM = 11, OTHER_STREAM = 12 };

static bool start_with(blobs_kinds pad_row) {
    fx_reset();
    fx_kinds[1] = pad_row;
    return fx_start();
}

static bool init_with(blobs_kinds first, blobs_kinds second) {
    blobs_config config;
    fx_reset();
    fx_kinds[0] = first;
    fx_kinds[1] = second;
    fx_kind_count = 2;
    config = blobs_fx_config();
    return blobs_init(&fx_store, &config);
}

static bool no_stream_open(void) {
    for (uint32_t index = 0; index < BLOBS_STREAMS; index++) {
        if (fx_store.streams[index].state != BLOBS_STREAM_FREE) return false;
    }
    return true;
}

static void check_nothing_for_pad(ctest_t *test) {
    fx_census census = fx_count_files();
    CHECK(test, no_stream_open());
    CHECK_EQ_U64(test, fx_queued(PAD), 0);
    CHECK_EQ_U64(test, census.finals, 0);
    CHECK_EQ_U64(test, census.stagings, 0);
    CHECK_EQ_U64(test, fx_scribe[PAD].stored, 0);
}

static void push_pad(ctest_t *test, uint16_t part_kind, uint16_t close_kind) {
    static fx_record record;
    record.system = PAD;
    for (uint32_t index = 0; index < 3; index++) {
        fx_part_record(&record, STREAM, index, PART);
        record.kind = part_kind;
        CHECK(test, fx_deliver(&record));
    }
    fx_close_record(&record, STREAM, 3, 3 * PART);
    record.kind = close_kind;
    CHECK(test, fx_deliver(&record));
}

static void t_a_row_without_writes_matches_no_part_or_close(ctest_t *test) {
    bool is_close = false;
    CHECK(test, start_with((blobs_kinds){.system = PAD, .part_kind = KIND_PART, .close_kind = KIND_CLOSE,
                                         .stored_kind = KIND_STORED, .stored_only = true}));
    CHECK_EQ_U64(test, blobs_row_taking(&fx_store, PAD, KIND_PART, &is_close), BLOBS_NO_ROW);
    CHECK_EQ_U64(test, blobs_row_taking(&fx_store, PAD, KIND_CLOSE, &is_close), BLOBS_NO_ROW);
    CHECK_EQ_U64(test, blobs_row_storing(&fx_store, PAD, KIND_STORED), 1);
    CHECK_EQ_U64(test, blobs_row_taking(&fx_store, INK, KIND_CLOSE, &is_close), 0);
    CHECK(test, is_close);
    push_pad(test, KIND_PART, KIND_CLOSE);
    CHECK(test, fx_run());
    check_nothing_for_pad(test);
    for (uint32_t index = 0; index < 3; index++) CHECK(test, fx_part(INK, OTHER_STREAM, index, PART));
    CHECK(test, fx_close(INK, OTHER_STREAM, 3, 3 * PART));
    CHECK(test, fx_run());
    CHECK_EQ_U64(test, fx_scribe[INK].stored, 1);
    CHECK_EQ_U64(test, fx_count_files().finals, 1);
}

static void t_a_part_for_a_system_without_part_kind_is_refused(ctest_t *test) {
    bool is_close = false;
    CHECK(test, start_with((blobs_kinds){.system = PAD, .stored_kind = KIND_STORED, .stored_only = true}));
    CHECK_EQ_U64(test, blobs_row_taking(&fx_store, PAD, 0, &is_close), BLOBS_NO_ROW);
    push_pad(test, KIND_PART, KIND_CLOSE);
    push_pad(test, 0, 0);
    CHECK(test, fx_run());
    check_nothing_for_pad(test);
    CHECK_EQ_U64(test, fx_bad_names, 0);
}

static void t_a_row_without_writes_needs_only_its_stored_kind(ctest_t *test) {
    blobs_kinds full = {.system = INK, .part_kind = KIND_PART, .close_kind = KIND_CLOSE, .stored_kind = KIND_STORED};
    blobs_kinds answers = {.system = INK, .part_kind = KIND_PART, .close_kind = KIND_PART, .stored_kind = OTHER_STORED,
                           .stored_only = true};
    CHECK(test, init_with(full, answers));
    CHECK(test, init_with(answers, full));
    answers.part_kind = KIND_STORED;
    answers.close_kind = KIND_STORED;
    CHECK(test, init_with(full, answers));
    answers.stored_kind = KIND_CLOSE;
    CHECK(test, !init_with(full, answers));
    CHECK(test, !init_with(answers, full));
    answers.stored_kind = KIND_STORED;
    CHECK(test, !init_with(full, answers));
    CHECK(test, !init_with(answers, answers));
    full.stored_only = true;
    answers.stored_kind = OTHER_STORED;
    CHECK(test, init_with(full, answers));
    answers.system = EV_MAX_SYSTEMS;
    CHECK(test, !init_with(full, answers));
}

CTEST_SUITE("blobs_rows",
            {"a_row_without_writes_matches_no_part_or_close", t_a_row_without_writes_matches_no_part_or_close},
            {"a_part_for_a_system_without_part_kind_is_refused", t_a_part_for_a_system_without_part_kind_is_refused},
            {"a_row_without_writes_needs_only_its_stored_kind", t_a_row_without_writes_needs_only_its_stored_kind})
