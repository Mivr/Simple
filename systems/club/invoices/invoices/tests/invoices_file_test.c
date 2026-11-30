#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invoices/tests/invfx.h"

static invfx_world_t g_world;
static ev_t g_out[INVFX_FACTS_CAP];

static void reset(void) {
    memset(&g_world, 0, sizeof g_world);
}

static invoices_file_t sample(void) {
    return invfx_file(1, INVFX_NOW_UTC);
}

static unsigned add(const invoices_file_t *file) {
    return invfx_run(&g_world, INVOICES_ADD_FILE, file, sizeof *file, g_out);
}

static bool add_refused(const invoices_file_t *file, uint8_t reason) {
    return invfx_refused(add(file), g_out, reason);
}

static unsigned mark(const invoices_mark_t *verdict) {
    return invfx_run(&g_world, INVOICES_MARK, verdict, sizeof *verdict, g_out);
}

static bool mark_refused(const invoices_mark_t *verdict, uint8_t reason) {
    return invfx_refused(mark(verdict), g_out, reason);
}

static void t_a_new_file_gets_the_next_id_and_keeps_the_rest(ctest_t *test) {
    invoices_file_t file = sample(), added;
    const invoices_record_t *record;
    reset();
    CHECK(test, invfx_answered(add(&file), g_out, INVOICES_FILE_ADDED));
    CHECK(test, ev_get(&g_out[0], invfx_row(INVOICES_FILE_ADDED), &added, sizeof added));
    CHECK_EQ_U64(test, added.invoice, 1);
    file.invoice = 1;
    CHECK_EQ_MEM(test, &added, sizeof added, &file, sizeof file);
    CHECK_EQ_U64(test, g_out[0].h.corr, 77);
    CHECK_EQ_U64(test, g_out[0].h.mono_ms, 4200);
    record = invoices_record(&g_world.slice, 1);
    CHECK(test, record != NULL);
    CHECK_EQ_U64(test, record->reader_state, INVOICES_NEW);
    CHECK_EQ_U64(test, record->size, file.size);
    CHECK_EQ_I64(test, record->seen_utc, INVFX_NOW_UTC);
    CHECK_EQ_MEM(test, record->checksum, 16, file.checksum, 16);
    CHECK(test, invoices_text_waiting(&g_world.texts, 1, INVOICES_FIELD_PATH));
    CHECK(test, invoices_text_waiting(&g_world.texts, 1, INVOICES_FIELD_DRIVE_ID));
    CHECK(test, invfx_send(&g_world, 1, INVOICES_FIELD_PATH, invfx_path));
    CHECK(test, invfx_send(&g_world, 1, INVOICES_FIELD_DRIVE_ID, invfx_drive_id));
    CHECK(test, invfx_is(invoices_text(&g_world.texts, 1, INVOICES_FIELD_PATH), invfx_path));
    CHECK(test, invfx_is(invoices_text(&g_world.texts, 1, INVOICES_FIELD_DRIVE_ID), invfx_drive_id));
    CHECK_EQ_U64(test, invfx_add(&g_world, 2), 2);
}

static void t_a_known_checksum_adds_nothing(ctest_t *test) {
    invoices_file_t again = sample();
    reset();
    CHECK_EQ_U64(test, invfx_add(&g_world, 1), 1);
    again.size = 99;
    again.path_len = 9;
    again.seen_utc = INVFX_NOW_UTC + 50;
    CHECK_EQ_U64(test, add(&again), 0);
    CHECK_EQ_U64(test, g_world.slice.n_records, 1);
    CHECK_EQ_U64(test, invoices_by_checksum(&g_world.slice, again.checksum), 1);
}

static void t_add_file_refuses_each_bad_field(ctest_t *test) {
    invoices_file_t file;
    reset();
    file = sample(), file.invoice = 1;
    CHECK(test, add_refused(&file, INVOICES_REJECT_BAD_FIELD));
    CHECK_EQ_U64(test, invfx_rejected(&g_out[0]).invoice, 1);
    CHECK_EQ_U64(test, invfx_rejected(&g_out[0]).command, INVOICES_ADD_FILE);
    file = sample(), file.size = 0;
    CHECK(test, add_refused(&file, INVOICES_REJECT_BAD_FIELD));
    file = sample(), file.seen_utc = 0;
    CHECK(test, add_refused(&file, INVOICES_REJECT_BAD_FIELD));
    file = sample(), file.modified_utc = -1;
    CHECK(test, add_refused(&file, INVOICES_REJECT_BAD_FIELD));
    file = sample(), file.mime = 0;
    CHECK(test, add_refused(&file, INVOICES_REJECT_BAD_FIELD));
    file = sample(), file.mime = 6;
    CHECK(test, add_refused(&file, INVOICES_REJECT_BAD_FIELD));
    file = sample(), file.path_len = 0;
    CHECK(test, add_refused(&file, INVOICES_REJECT_BAD_FIELD));
    file = sample(), file.drive_id_len = 0;
    CHECK(test, add_refused(&file, INVOICES_REJECT_BAD_FIELD));
    file = sample(), file.drive_id_len = 65;
    CHECK(test, add_refused(&file, INVOICES_REJECT_BAD_FIELD));
    file = sample(), file.reserved[28] = 1;
    CHECK(test, add_refused(&file, INVOICES_REJECT_BAD_FIELD));
    file = sample(), memset(file.checksum, 0, sizeof file.checksum);
    CHECK(test, add_refused(&file, INVOICES_REJECT_BAD_FIELD));
    CHECK_EQ_U64(test, g_world.slice.n_records, 0);
    CHECK_EQ_U64(test, g_world.slice.n_rejected, 11);
}

static void t_the_first_failure_wins_over_a_known_checksum(ctest_t *test) {
    invoices_file_t file = sample();
    reset();
    CHECK_EQ_U64(test, invfx_add(&g_world, 1), 1);
    file.size = 0;
    CHECK(test, add_refused(&file, INVOICES_REJECT_BAD_FIELD));
    file = sample(), file.modified_utc = 0, file.drive_id_len = 64, file.path_len = 255;
    CHECK_EQ_U64(test, add(&file), 0);
}

static void t_other_types_and_null_arguments_produce_nothing(ctest_t *test) {
    invoices_file_t file = sample();
    ev_t command = invfx_ev(INVOICES_ADD_FILE, &file, sizeof file);
    ev_t fact = invfx_ev(INVOICES_FILE_ADDED, &file, sizeof file);
    const void *slices[5] = {&g_world.slice, &g_world.texts, &g_world.ledger, &g_world.notify, NULL};
    rx_emit_t emit = {g_out, 0, 1};
    reset();
    command.h.ver = 2;
    CHECK_EQ_U64(test, invfx_react(&g_world, &command, g_out), 0);
    CHECK_EQ_U64(test, invfx_react(&g_world, &fact, g_out), 0);
    command.h.ver = INVOICES_TYPE_VERSION;
    invoices_react(slices, &command, &emit);
    CHECK_EQ_U64(test, emit.n, 0);
    invoices_react(NULL, &command, &emit);
    invoices_react(slices, NULL, &emit);
    CHECK_EQ_U64(test, emit.n, 0);
    CHECK_EQ_U64(test, invfx_react(&g_world, &command, g_out), 1);
}

static void t_a_mark_makes_a_record_not_an_invoice(ctest_t *test) {
    invoices_mark_t verdict = invfx_mark(1, 15);
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, invfx_today(), 0), 1);
    CHECK(test, invfx_answered(mark(&verdict), g_out, INVOICES_MARKED));
    CHECK_EQ_U64(test, invoices_state(&g_world.slice, 1), INVOICES_NOT_INVOICE);
    CHECK_EQ_U64(test, invoices_record(&g_world.slice, 1)->decided_by, INVFX_PERSON);
    CHECK(test, invoices_text_waiting(&g_world.texts, 1, INVOICES_FIELD_PERSON_NOTE));
    CHECK(test, invfx_send(&g_world, 1, INVOICES_FIELD_PERSON_NOTE, "a delivery note"));
    CHECK(test, !invfx_send(&g_world, 1, INVOICES_FIELD_PERSON_NOTE, "a delivery note too"));
}

static void t_mark_refusals_in_check_order(ctest_t *test) {
    invoices_mark_t verdict;
    invoices_payment_t paid = invfx_payment(2, INVOICES_PAID_ELSEWHERE, 0);
    paid.note_len = 5;
    reset();
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 1, invfx_today(), 0), 1);
    CHECK_EQ_U64(test, invfx_invoice(&g_world, 2, invfx_today(), 0), 2);
    verdict = invfx_mark(1, 4), verdict.verdict = INVOICES_VERDICT_INVOICE;
    CHECK(test, mark_refused(&verdict, INVOICES_REJECT_BAD_FIELD));
    verdict = invfx_mark(1, 4), verdict.person = 0;
    CHECK(test, mark_refused(&verdict, INVOICES_REJECT_BAD_FIELD));
    verdict = invfx_mark(1, 4), verdict.decided_utc = 0;
    CHECK(test, mark_refused(&verdict, INVOICES_REJECT_BAD_FIELD));
    verdict = invfx_mark(1, 0);
    CHECK(test, mark_refused(&verdict, INVOICES_REJECT_BAD_FIELD));
    verdict = invfx_mark(1, 161);
    CHECK(test, mark_refused(&verdict, INVOICES_REJECT_BAD_FIELD));
    verdict = invfx_mark(1, 4), verdict.reserved[5] = 1;
    CHECK(test, mark_refused(&verdict, INVOICES_REJECT_BAD_FIELD));
    verdict = invfx_mark(0, 4);
    CHECK(test, mark_refused(&verdict, INVOICES_REJECT_UNKNOWN));
    verdict = invfx_mark(3, 4);
    CHECK(test, mark_refused(&verdict, INVOICES_REJECT_UNKNOWN));
    CHECK_EQ_U64(test, invfx_rejected(&g_out[0]).invoice, 3);
    verdict = invfx_mark(1, 4);
    CHECK(test, invfx_answered(mark(&verdict), g_out, INVOICES_MARKED));
    CHECK(test, mark_refused(&verdict, INVOICES_REJECT_ALREADY_MARKED));
    CHECK(test, invfx_answered(invfx_run(&g_world, INVOICES_SET_PAYMENT, &paid, sizeof paid, g_out), g_out,
                               INVOICES_PAYMENT_SET));
    verdict = invfx_mark(2, 4);
    CHECK(test, mark_refused(&verdict, INVOICES_REJECT_LINKED));
    verdict = invfx_mark(1, 0);
    CHECK(test, mark_refused(&verdict, INVOICES_REJECT_BAD_FIELD));
}

CTEST_SUITE("invoices_file",
    {"a_new_file_gets_the_next_id_and_keeps_the_rest", t_a_new_file_gets_the_next_id_and_keeps_the_rest},
    {"a_known_checksum_adds_nothing", t_a_known_checksum_adds_nothing},
    {"add_file_refuses_each_bad_field", t_add_file_refuses_each_bad_field},
    {"the_first_failure_wins_over_a_known_checksum", t_the_first_failure_wins_over_a_known_checksum},
    {"other_types_and_null_arguments_produce_nothing", t_other_types_and_null_arguments_produce_nothing},
    {"a_mark_makes_a_record_not_an_invoice", t_a_mark_makes_a_record_not_an_invoice},
    {"mark_refusals_in_check_order", t_mark_refusals_in_check_order})
