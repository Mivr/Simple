#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum { CELLS = 5, CHANGE = 4242 };

enum { ROW_NONE, ROW_ACTIVE, ROW_CANCELLED, ROW_INVALID, ROW_OTHER };

static const char notes[] = "Тиха маса в ъгъла";

typedef struct cell {
    uint8_t row;
    uint8_t verdict;
    const char *reason;
} cell;

static fx_row row_room;

static uint64_t fnv(const char *text) {
    uint64_t hash = 0xcbf29ce484222325u;
    for (size_t place = 0; text[place] != '\0'; place++) {
        hash ^= (uint8_t)text[place];
        hash *= 0x100000001b3u;
    }
    return hash;
}

static d1_arg_change arg_of(uint8_t kind, uint8_t rounds) {
    d1_arg_change arg;
    memset(&arg, 0, sizeof arg);
    arg.change = CHANGE;
    arg.rounds = rounds;
    arg.kind = kind;
    arg.fields = kind == RESERVATIONS_KIND_UPDATE ? RESERVATIONS_CHANGE_TABLE | RESERVATIONS_CHANGE_NOTES
                                                  : RESERVATIONS_CHANGE_STATUS;
    if (kind == RESERVATIONS_KIND_UPDATE) memcpy(arg.table, "M2", 2);
    arg.notes_hash = fnv(notes);
    fx_id(fx_resv_one, arg.resv);
    return arg;
}

static core_str_t answer_with(uint8_t row) {
    row_room = fx_resv_row(fx_quoted(fx_resv_one));
    row_room.value[FX_COL_TBL] = "\"M2\"";
    row_room.value[FX_COL_NOTES] = fx_quoted(notes);
    if (row == ROW_CANCELLED) row_room.value[FX_COL_STATUS] = "\"cancelled\"";
    if (row == ROW_INVALID) row_room.value[FX_COL_PARTY] = "0";
    if (row == ROW_OTHER) row_room.value[FX_COL_NOTES] = "\"Друга маса\"";
    return fx_answer(&row_room, row == ROW_NONE ? 0 : 1);
}

static uint8_t check(uint8_t kind, uint8_t rounds, core_str_t body, d1_done_change *done) {
    d1_arg_change arg = arg_of(kind, rounds);
    uint8_t raw[D1_DONE_BYTES];
    uint8_t outcome;
    memset(raw, 0, sizeof raw);
    outcome = bench_call_done(D1_OP_CHECK, &arg, body, raw);
    memcpy(done, raw, sizeof *done);
    return outcome;
}

static bool reason_is(const d1_done_change *done, const char *reason) {
    char want[D1_DONE_CHANGE_TAIL_BYTES];
    memset(want, 0, sizeof want);
    memcpy(want, reason, strlen(reason));
    return memcmp(done->reserved_tail, want, sizeof want) == 0;
}

static void run_cells(ctest_t *test, uint8_t kind, const cell *cells, size_t count) {
    CHECK(test, d1_parse_bench_open());
    for (size_t place = 0; place < count; place++) {
        d1_done_change done;
        CHECK_EQ_U64(test, check(kind, 0, answer_with(cells[place].row), &done), OUTCALL_OUTCOME_OK);
        CHECK_EQ_U64(test, done.verdict, cells[place].verdict);
        CHECK_EQ_U64(test, done.change, CHANGE);
        CHECK(test, reason_is(&done, cells[place].reason));
        CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT), cells[place].row == ROW_NONE ||
                                                                                cells[place].row == ROW_INVALID
                                                                            ? 0
                                                                            : 1);
    }
}

static void t_check_judges_every_cell_of_an_update(ctest_t *test) {
    const cell cells[CELLS] = {{ROW_NONE, D1_DONE_FAILED, "website: no such row"},
                               {ROW_CANCELLED, D1_DONE_FAILED, "website: reservation is cancelled"},
                               {ROW_ACTIVE, D1_DONE_APPLIED, ""},
                               {ROW_OTHER, D1_DONE_NOT_APPLIED, ""},
                               {ROW_INVALID, D1_DONE_NOT_APPLIED, ""}};
    run_cells(test, RESERVATIONS_KIND_UPDATE, cells, CELLS);
}

static void t_check_judges_every_cell_of_a_cancel(ctest_t *test) {
    const cell cells[4] = {{ROW_NONE, D1_DONE_FAILED, "website: no such row"},
                           {ROW_CANCELLED, D1_DONE_APPLIED, ""},
                           {ROW_ACTIVE, D1_DONE_NOT_APPLIED, ""},
                           {ROW_INVALID, D1_DONE_NOT_APPLIED, ""}};
    run_cells(test, RESERVATIONS_KIND_CANCEL, cells, 4);
}

static void t_check_judges_every_cell_of_a_reinstate(ctest_t *test) {
    const cell cells[4] = {{ROW_NONE, D1_DONE_FAILED, "website: no such row"},
                           {ROW_CANCELLED, D1_DONE_NOT_APPLIED, ""},
                           {ROW_ACTIVE, D1_DONE_APPLIED, ""},
                           {ROW_INVALID, D1_DONE_NOT_APPLIED, ""}};
    run_cells(test, RESERVATIONS_KIND_REINSTATE, cells, 4);
}

static void t_check_judges_every_cell_of_a_booking(ctest_t *test) {
    const cell cells[4] = {{ROW_NONE, D1_DONE_NOT_APPLIED, ""},
                           {ROW_CANCELLED, D1_DONE_APPLIED, ""},
                           {ROW_ACTIVE, D1_DONE_APPLIED, ""},
                           {ROW_INVALID, D1_DONE_APPLIED, ""}};
    run_cells(test, RESERVATIONS_KIND_BOOK, cells, 4);
}

static void t_not_applied_after_five_rounds_fails(ctest_t *test) {
    d1_done_change done;
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_U64(test, check(RESERVATIONS_KIND_CANCEL, D1_PARSE_PUSH_ROUNDS_MAX - 1, answer_with(ROW_ACTIVE), &done),
                 OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.verdict, D1_DONE_NOT_APPLIED);
    CHECK_EQ_U64(test, check(RESERVATIONS_KIND_CANCEL, D1_PARSE_PUSH_ROUNDS_MAX, answer_with(ROW_ACTIVE), &done),
                 OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, done.verdict, D1_DONE_FAILED);
    CHECK(test, reason_is(&done, "website: change did not take effect"));
}

static void t_a_verdict_waits_for_a_complete_successful_document(ctest_t *test) {
    d1_done_change done;
    CHECK(test, d1_parse_bench_open());
    row_room = fx_resv_row(fx_quoted(fx_resv_one));
    fx_doc_start();
    fx_open_rows();
    fx_put_row(&row_room);
    d1_parse_fx_put("],\"success\":true");
    CHECK_EQ_U64(test, check(RESERVATIONS_KIND_REINSTATE, 0, d1_parse_fx_doc(), &done), OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, bench_count(OUTSIDE_FOREIGN_RESERVATIONS_PUT), 1);
    CHECK_EQ_U64(test, done.verdict, D1_DONE_NONE);
    fx_doc_start();
    fx_open_rows();
    fx_put_row(&row_room);
    fx_close_rows(",\"success\":false", NULL);
    CHECK_EQ_U64(test, check(RESERVATIONS_KIND_REINSTATE, 0, d1_parse_fx_doc(), &done), OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, done.verdict, D1_DONE_NONE);
}

CTEST_SUITE("d1_parse_check", {"check_judges_every_cell_of_an_update", t_check_judges_every_cell_of_an_update},
            {"check_judges_every_cell_of_a_cancel", t_check_judges_every_cell_of_a_cancel},
            {"check_judges_every_cell_of_a_reinstate", t_check_judges_every_cell_of_a_reinstate},
            {"check_judges_every_cell_of_a_booking", t_check_judges_every_cell_of_a_booking},
            {"not_applied_after_five_rounds_fails", t_not_applied_after_five_rounds_fails},
            {"a_verdict_waits_for_a_complete_successful_document",
             t_a_verdict_waits_for_a_complete_successful_document})
