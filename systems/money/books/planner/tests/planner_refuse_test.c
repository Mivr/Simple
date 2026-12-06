#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/planner/tests/planner_world.h"

static const char main_iban[] = "BG51EXMP96611020345678";

typedef struct refusal_case {
    books_match_member members[2];
    uint32_t count;
    uint8_t reason;
    uint8_t undocumented;
    uint8_t refusal;
    uint8_t item;
    int64_t given;
} refusal_case;

static bool refusal_lines(void) {
    if (scene_line(1, "2026-10-03", -2000, SCENE_KIND_FEE) != 1) return false;
    if (scene_line(1, "2026-11-04", -3000, SCENE_KIND_FEE) != 2) return false;
    if (scene_line(2, "2026-11-05", 1000, SCENE_KIND_TRANSFER_IN) != 3) return false;
    if (scene_line(1, "2026-12-01", 2000, SCENE_KIND_TRANSFER_IN) != 4) return false;
    if (scene_line(1, "2026-11-06", -500, SCENE_KIND_FEE) != 5 || scene_settle(5, BOOKS_REASON_FEE) != 1) return false;
    if (scene_line(1, "2026-11-07", -700, SCENE_KIND_FEE) != 6) return false;
    return scene_void(BOOKS_VOID_LINE, 6, BOOKS_VOID_DUPLICATE);
}

static bool refusal_world(void) {
    if (!scene_open() || !scene_match_world() || !refusal_lines()) return false;
    if (scene_invoice(3000, INVOICES_KIND_PROFORMA, "P1", NULL) != 1) return false;
    if (scene_request(3000, main_iban, "2026-11-01") != 1) return false;
    return scene_request_status(1, MONEY_BANK_CANCELLED) && scene_close_month("2026-10-01");
}

static const refusal_case cases[] = {
    {{{0, 1, BOOKS_MEMBER_LINE, 0, {0}}, {0, 0, 0, 0, {0}}}, 1, BOOKS_REASON_FEE, 0, PLANNER_FAIL_CLOSED, 0, 0},
    {{{0, 5, BOOKS_MEMBER_LINE, 0, {0}}, {0, 0, 0, 0, {0}}}, 1, BOOKS_REASON_FEE, 0, PLANNER_FAIL_HELD, 0, 0},
    {{{0, 6, BOOKS_MEMBER_LINE, 0, {0}}, {0, 0, 0, 0, {0}}}, 1, BOOKS_REASON_FEE, 0, PLANNER_FAIL_VOIDED, 0, 0},
    {{{0, 2, BOOKS_MEMBER_LINE, 0, {0}}, {0, 1, BOOKS_MEMBER_INVOICE, 0, {0}}}, 2, 0, 0, PLANNER_FAIL_UNUSABLE, 1, 0},
    {{{0, 2, BOOKS_MEMBER_LINE, 0, {0}}, {0, 1, BOOKS_MEMBER_REQUEST, 0, {0}}}, 2, 0, 0, PLANNER_FAIL_CANCELLED, 1, 0},
    {{{3100, 2, BOOKS_MEMBER_LINE, 1, {0}}, {0, 0, 0, 0, {0}}}, 1, BOOKS_REASON_FEE, 0, PLANNER_FAIL_OVER, 0, 3000},
    {{{0, 3, BOOKS_MEMBER_LINE, 0, {0}}, {0, 0, 0, 0, {0}}}, 1, BOOKS_REASON_FEE, 0, PLANNER_FAIL_SIGN, 1, 0},
    {{{0, 4, BOOKS_MEMBER_LINE, 0, {0}}, {0, 2, BOOKS_MEMBER_LINE, 0, {0}}}, 2, 0, 0, PLANNER_FAIL_SPAN, 1, 0},
    {{{0, 3, BOOKS_MEMBER_LINE, 0, {0}}, {0, 0, 0, 0, {0}}}, 1, BOOKS_REASON_CARD_INCOME, 0, PLANNER_FAIL_NIGHT, 0, 0},
    {{{0, 2, BOOKS_MEMBER_LINE, 0, {0}}, {0, 0, 0, 0, {0}}}, 1, BOOKS_REASON_UNDOCUMENTED, 1, PLANNER_FAIL_PAYEE, 0, 0},
    {{{0, 2, BOOKS_MEMBER_LINE, 0, {0}}, {0, 0, 0, 0, {0}}}, 1, BOOKS_REASON_OTHER, 0, PLANNER_FAIL_NOTE, 0, 0},
    {{{0, 2, BOOKS_MEMBER_LINE, 0, {0}}, {0, 0, 0, 0, {0}}}, 1, BOOKS_REASON_COUNT_DIFFERENCE, 0, PLANNER_FAIL_UNUSABLE, 1, 0},
};

static bool answered_as(const refusal_case *given, const books_answered *answered) {
    uint32_t count = given->count + (given->reason != 0 ? 1u : 0u);
    if (answered->outcome != BOOKS_OUTCOME_REFUSED || answered->refusal != given->refusal) return false;
    if (answered->item != given->item || answered->count != count) return false;
    return given->given == 0 || answered->amount_cents == given->given;
}

static bool refused_as(const refusal_case *given) {
    scene_why why = scene_reason(given->reason);
    uint32_t members = scene_matches()->n_members;
    const books_answered *answered;
    why.undocumented = given->undocumented;
    why.night = given->undocumented != 0 ? scene_day("2026-11-03") : 0;
    answered = direct_match(given->members, given->count, &why);
    if (!direct_sound() || direct_total() != 1 || scene_matches()->n_members != members) return false;
    return answered_as(given, answered);
}

static void t_match_refuses_before_submitting_anything(ctest_t *test) {
    CHECK(test, refusal_world());
    for (size_t position = 0; position < sizeof cases / sizeof cases[0]; position++) {
        CHECK(test, refused_as(&cases[position]));
    }
}

static void t_a_refusal_names_the_month_and_the_holder(ctest_t *test) {
    CHECK(test, refusal_world());
    CHECK(test, refused_as(&cases[0]));
    CHECK_EQ_I64(test, direct_answer()->month_day, scene_day("2026-10-03"));
    CHECK(test, refused_as(&cases[1]));
    CHECK_EQ_U64(test, direct_answer()->match, 1);
    CHECK(test, direct_answer()->item_kind == BOOKS_MEMBER_LINE && direct_answer()->subject == 5);
    CHECK(test, refused_as(&cases[7]));
    CHECK_EQ_I64(test, direct_answer()->month_day, scene_day("2026-11-04"));
    CHECK_EQ_I64(test, direct_answer()->from_day, scene_day("2026-12-01"));
}

static bool three_fee_lines(void) {
    if (!scene_open() || !scene_match_world()) return false;
    if (scene_line(1, "2026-11-03", -30, SCENE_KIND_FEE) != 1) return false;
    if (scene_line(1, "2026-11-04", -40, SCENE_KIND_FEE) != 2) return false;
    return scene_line(1, "2026-11-05", -50, SCENE_KIND_FEE) == 3;
}

static void t_a_failing_sink_stops_the_match(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 1)};
    scene_why fee = scene_reason(BOOKS_REASON_FEE);
    books_recon_rejected rejected;
    CHECK(test, three_fee_lines());
    direct_drop_reads(true);
    CHECK_EQ_U64(test, direct_match(members, 1, &fee)->outcome, BOOKS_OUTCOME_BROKEN);
    CHECK(test, direct_sound() && direct_total() == 1);
    direct_drop_reads(false);
    scene_matches()->n_matches = RECON_MATCHES_CAP;
    CHECK_EQ_U64(test, direct_match(members, 1, &fee)->refusal, PLANNER_FAIL_REJECTED);
    CHECK_EQ_U64(test, direct_answer()->reopens, BOOKS_RECON_REJECT_FULL);
    CHECK(test, direct_find(BOOKS_RECON_REJECTED, 0, &rejected, sizeof rejected));
    CHECK(test, rejected.reason == BOOKS_RECON_REJECT_FULL && rejected.request == BOOKS_REQUEST_MATCH);
    CHECK(test, direct_sound() && direct_total() == 2 && direct_count(BOOKS_RECON_MEMBER_ADDED) == 0);
}

static void t_a_failed_member_stops_with_the_old_words(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 1)};
    scene_why fee = scene_reason(BOOKS_REASON_FEE);
    const books_answered *answered;
    CHECK(test, three_fee_lines());
    scene_matches()->n_members = RECON_MEMBERS_CAP - 1u;
    answered = direct_match(members, 1, &fee);
    CHECK(test, direct_sound() && answered->outcome == BOOKS_OUTCOME_REFUSED);
    CHECK(test, answered->refusal == PLANNER_FAIL_INCOMPLETE && answered->item == 1 && answered->count == 2);
    CHECK_EQ_U64(test, answered->match, 1);
    CHECK(test, direct_count(BOOKS_RECON_MEMBER_ADDED) == 1 && direct_count(BOOKS_RECON_REJECTED) == 1);
    CHECK_EQ_U64(test, recon_match_of(scene_matches(), 1)->n_members, 1);
}

static void t_each_stops_at_the_member_that_fails(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 1), scene_member(BOOKS_MEMBER_LINE, 2),
                                    scene_member(BOOKS_MEMBER_LINE, 3)};
    scene_why fee = scene_reason(BOOKS_REASON_FEE);
    const books_answered *answered;
    fee.each = 1;
    CHECK(test, three_fee_lines());
    scene_matches()->n_members = RECON_MEMBERS_CAP - 3u;
    answered = direct_match(members, 3, &fee);
    CHECK_EQ_U64(test, direct_sound(), true);
    CHECK_EQ_I64(test, answered->outcome, BOOKS_OUTCOME_REFUSED);
    CHECK_EQ_I64(test, answered->status, 1);
    CHECK_EQ_I64(test, answered->added, 1);
    CHECK_EQ_I64(test, answered->offset, 1);
    CHECK_EQ_I64(test, answered->count, 3);
    CHECK_EQ_I64(test, answered->refusal, PLANNER_FAIL_INCOMPLETE);
    CHECK_EQ_I64(test, answered->match, 2);
    CHECK_EQ_I64(test, answered->item, 1);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_MEMBER_ADDED), 3);
}

static void t_a_note_not_answered_is_a_warning(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 1)};
    scene_why other = scene_reason(BOOKS_REASON_OTHER);
    books_recon_member_added added;
    core_str_t stored;
    other.note = "gift card";
    CHECK(test, scene_open() && scene_match_world());
    CHECK_EQ_U64(test, scene_line(1, "2026-11-03", -1250, SCENE_KIND_FEE), 1);
    CHECK_EQ_U64(test, direct_match(members, 1, &other)->outcome, BOOKS_OUTCOME_DONE);
    CHECK(test, direct_find(BOOKS_RECON_MEMBER_ADDED, 0, &added, sizeof added) && added.note_len == 0);
    CHECK(test, direct_find(BOOKS_RECON_MEMBER_ADDED, 1, &added, sizeof added) && added.note_len == 9);
    stored = recon_text(scene_matches(), 1, BOOKS_RECON_TEXT_NOTE);
    CHECK(test, stored.len == 9 && memcmp(stored.ptr, "gift card", 9) == 0);
}

CTEST_SUITE("planner_refuse", {"match_refuses_before_submitting_anything", t_match_refuses_before_submitting_anything},
            {"a_refusal_names_the_month_and_the_holder", t_a_refusal_names_the_month_and_the_holder},
            {"a_failing_sink_stops_the_match", t_a_failing_sink_stops_the_match},
            {"a_failed_member_stops_with_the_old_words", t_a_failed_member_stops_with_the_old_words},
            {"each_stops_at_the_member_that_fails", t_each_stops_at_the_member_that_fails},
            {"a_note_not_answered_is_a_warning", t_a_note_not_answered_is_a_warning})
