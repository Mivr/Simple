#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1wire/tests/d1fx.h"

enum { HTTP_OK = 200, CELLS = 5 };

enum { ROW_NONE, ROW_ACTIVE, ROW_CANCELLED, ROW_INVALID, ROW_OTHER };

static const int64_t at_utc = 1796497200;
static const char notes[] = "Тиха маса";

typedef struct {
    uint8_t row;
    uint8_t verdict;
    const char *reason;
} cell_t;

static d1fx_row_t g_row;
static char g_id_json[40];

static resv_request_t request_of(uint8_t kind) {
    resv_request_t request;
    memset(&request, 0, sizeof request);
    request.at_utc = at_utc;
    request.person = D1FX_PERSON;
    request.kind = kind;
    request.fields = kind == RESV_UPDATE ? RESV_F_TABLE | RESV_F_NOTES : RESV_F_STATUS;
    request.texts = kind == RESV_UPDATE ? RESV_T_NOTES : kind == RESV_CANCEL ? RESV_T_REASON : 0;
    if (kind == RESV_UPDATE) memcpy(request.table, "C7", 2);
    if (kind != RESV_BOOK) d1fx_id(d1fx_resv_a, request.resv);
    if (kind != RESV_BOOK) return request;
    d1fx_id(d1fx_event_a, request.event);
    memcpy(request.table, "A1", 2);
    memcpy(request.lang, "en", 2);
    request.fields = RESV_F_BOOK;
    request.texts = RESV_T_NAME;
    request.party = 2;
    request.arrival_min = 1200;
    return request;
}

static uint32_t waiting(uint8_t kind) {
    const char *texts[5] = {"Иван Пример", NULL, NULL, notes, "Гостът се обади"};
    resv_request_t request = request_of(kind);
    const resv_change_t *change;
    uint32_t ident;
    d1fx_reset();
    if (!d1fx_prepare()) return 0;
    if (kind != RESV_BOOK && !d1fx_put_resv(d1fx_resv_a, d1fx_event_a, kind == RESV_REINSTATE ? RESV_CANCELLED : 1)) {
        return 0;
    }
    ident = d1fx_request(&request, texts);
    change = resv_change(d1fx_resv(), ident);
    if (change == NULL) return 0;
    g_id_json[0] = '"';
    (void)club_id_to_uuid_text(change->request.resv, g_id_json + 1, 37);
    g_id_json[37] = '"';
    d1fx_forget_commands();
    return ident;
}

static core_str_t answer_with(uint8_t row) {
    g_row = d1fx_resv_row(g_id_json);
    g_row.value[D1FX_COL_TBL] = "\"C7\"";
    g_row.value[D1FX_COL_NOTES] = d1fx_quoted(notes);
    if (row == ROW_CANCELLED) g_row.value[D1FX_COL_STATUS] = "\"cancelled\"";
    if (row == ROW_INVALID) g_row.value[D1FX_COL_PARTY] = "0";
    if (row == ROW_OTHER) g_row.value[D1FX_COL_NOTES] = "\"Друга маса\"";
    return d1fx_answer(&g_row, row == ROW_NONE ? 0 : 1);
}

static club_net_outcome_t check(uint32_t change, uint8_t rounds, core_str_t body, d1_done_change_t *done) {
    uint8_t raw[CLUB_NET_DONE_ARG_BYTES];
    resv_outbound_t outbound;
    d1_arg_change_t arg;
    club_net_wanted_t wanted;
    club_net_outcome_t outcome;
    memset(&arg, 0, sizeof arg);
    if (resv_outbound(d1fx_resv(), d1fx_texts(), change, &outbound)) (void)d1wire_change_arg(&outbound, rounds, &arg);
    wanted = d1fx_wanted(D1_OP_CHECK, &arg, sizeof arg);
    outcome = d1fx_parse(&wanted, HTTP_OK, body, raw);
    memcpy(done, raw, sizeof *done);
    return outcome;
}

static bool settled_as(uint32_t change, uint8_t verdict, const char *reason) {
    resv_outcome_t outcome;
    size_t last = d1fx_n_commands() - 1;
    memset(&outcome, 0, sizeof outcome);
    outcome.change = change;
    if (verdict == D1_DONE_NOT_APPLIED) {
        return d1fx_count_type(RESV_APPLY) == 0 && d1fx_count_type(RESV_FAIL) == 0;
    }
    if (verdict == D1_DONE_APPLIED) return d1fx_command_is(last, RESV_APPLY, &outcome, sizeof outcome);
    memcpy(outcome.reason, reason, strlen(reason));
    return d1fx_command_is(last, RESV_FAIL, &outcome, sizeof outcome);
}

static void run_cells(ctest_t *t, uint8_t kind, const cell_t *cells, size_t count) {
    for (size_t pos = 0; pos < count; pos++) {
        uint32_t change = waiting(kind);
        d1_done_change_t done;
        CHECK(t, change != 0);
        CHECK_EQ_I64(t, check(change, 0, answer_with(cells[pos].row), &done), CLUB_NET_OK);
        CHECK_EQ_U64(t, done.verdict, cells[pos].verdict);
        CHECK_EQ_U64(t, done.change, change);
        CHECK(t, settled_as(change, cells[pos].verdict, cells[pos].reason));
        CHECK_EQ_U64(t, d1fx_rejections(), 0);
    }
}

static void t_check_judges_every_cell_of_an_update(ctest_t *t) {
    const cell_t cells[CELLS] = {{ROW_NONE, D1_DONE_FAILED, "website: no such row"},
                                 {ROW_CANCELLED, D1_DONE_FAILED, "website: reservation is cancelled"},
                                 {ROW_ACTIVE, D1_DONE_APPLIED, ""},
                                 {ROW_OTHER, D1_DONE_NOT_APPLIED, ""},
                                 {ROW_INVALID, D1_DONE_NOT_APPLIED, ""}};
    run_cells(t, RESV_UPDATE, cells, CELLS);
}

static void t_check_judges_every_cell_of_a_cancel(ctest_t *t) {
    const cell_t cells[4] = {{ROW_NONE, D1_DONE_FAILED, "website: no such row"},
                             {ROW_CANCELLED, D1_DONE_APPLIED, ""},
                             {ROW_ACTIVE, D1_DONE_NOT_APPLIED, ""},
                             {ROW_INVALID, D1_DONE_NOT_APPLIED, ""}};
    run_cells(t, RESV_CANCEL, cells, 4);
}

static void t_check_judges_every_cell_of_a_reinstate(ctest_t *t) {
    const cell_t cells[4] = {{ROW_NONE, D1_DONE_FAILED, "website: no such row"},
                             {ROW_CANCELLED, D1_DONE_NOT_APPLIED, ""},
                             {ROW_ACTIVE, D1_DONE_APPLIED, ""},
                             {ROW_INVALID, D1_DONE_NOT_APPLIED, ""}};
    run_cells(t, RESV_REINSTATE, cells, 4);
}

static void t_check_judges_every_cell_of_a_booking(ctest_t *t) {
    const cell_t cells[4] = {{ROW_NONE, D1_DONE_NOT_APPLIED, ""},
                             {ROW_CANCELLED, D1_DONE_APPLIED, ""},
                             {ROW_ACTIVE, D1_DONE_APPLIED, ""},
                             {ROW_INVALID, D1_DONE_APPLIED, ""}};
    run_cells(t, RESV_BOOK, cells, 4);
}

static void t_not_applied_after_five_rounds_fails(ctest_t *t) {
    uint32_t change = waiting(RESV_CANCEL);
    d1_done_change_t done;
    CHECK_EQ_I64(t, check(change, D1_PUSH_ROUNDS_MAX - 1, answer_with(ROW_ACTIVE), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done.verdict, D1_DONE_NOT_APPLIED);
    CHECK_EQ_I64(t, check(change, D1_PUSH_ROUNDS_MAX, answer_with(ROW_ACTIVE), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done.verdict, D1_DONE_FAILED);
    CHECK(t, settled_as(change, D1_DONE_FAILED, "website: change did not take effect"));
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_apply_and_fail_wait_for_a_complete_successful_document(ctest_t *t) {
    uint32_t change = waiting(RESV_REINSTATE);
    d1_done_change_t done;
    g_row = d1fx_resv_row(g_id_json);
    d1fx_doc_start();
    d1fx_open_rows();
    d1fx_put_row(&g_row);
    d1fx_put("],\"success\":true");
    CHECK_EQ_I64(t, check(change, 0, d1fx_doc(), &done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, d1fx_count_type(RESV_PUT), 1);
    CHECK_EQ_U64(t, d1fx_count_type(RESV_APPLY), 0);
    d1fx_doc_start();
    d1fx_open_rows();
    d1fx_put_row(&g_row);
    d1fx_close_rows(",\"success\":false", NULL);
    CHECK_EQ_I64(t, check(change, 0, d1fx_doc(), &done), CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, done.verdict, D1_DONE_NONE);
    CHECK_EQ_U64(t, d1fx_count_type(RESV_APPLY) + d1fx_count_type(RESV_FAIL), 0);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

CTEST_SUITE("d1wire_check", {"check_judges_every_cell_of_an_update", t_check_judges_every_cell_of_an_update},
            {"check_judges_every_cell_of_a_cancel", t_check_judges_every_cell_of_a_cancel},
            {"check_judges_every_cell_of_a_reinstate", t_check_judges_every_cell_of_a_reinstate},
            {"check_judges_every_cell_of_a_booking", t_check_judges_every_cell_of_a_booking},
            {"not_applied_after_five_rounds_fails", t_not_applied_after_five_rounds_fails},
            {"apply_and_fail_wait_for_a_complete_successful_document",
             t_apply_and_fail_wait_for_a_complete_successful_document})
