#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/notify/alerts/tests/nfx.h"

enum { OPEN_ONE = 1, DONE_PLAIN = 2, DONE_NOTED = 3, NOTE_BYTES = 60 };

static nfx_store_t g_store;
static const char *const k_note = "paid by transfer on 2026-12-04, after the bank holiday ends.";

static bool scene(void) {
    uint32_t number;
    nfx_reset(&g_store);
    for (number = 1; number <= DONE_NOTED; number++) {
        if (nfx_open(&g_store, NOTIFY_KIND_INVOICE_UNPAID, number) != number) return false;
    }
    return strlen(k_note) == NOTE_BYTES && nfx_mark(&g_store, DONE_PLAIN, 0) == NFX_ACCEPTED &&
           nfx_mark(&g_store, DONE_NOTED, NOTE_BYTES) == NFX_ACCEPTED;
}

static uint8_t send_part(const textparts_part_t *part) {
    return nfx_send(&g_store, NOTIFY_PUT_NOTE, part, sizeof *part);
}

static bool refused_as(uint8_t reason, uint32_t notification) {
    notify_rejected_t rejected = nfx_rejected(nfx_last());
    return rejected.reason == reason && rejected.id == notification && rejected.command == NOTIFY_PUT_NOTE;
}

static void t_parts_in_order_complete_the_note(ctest_t *t) {
    CHECK(t, scene());
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED, k_note, 0), NFX_ACCEPTED);
    CHECK_EQ_U64(t, nfx_last()->h.type, NOTIFY_NOTE_SET);
    CHECK(t, !notify_note_complete(&g_store.notes, DONE_NOTED));
    CHECK_EQ_U64(t, notify_note(&g_store.notes, DONE_NOTED).len, 0);
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED, k_note, 1), NFX_ACCEPTED);
    CHECK(t, notify_note_complete(&g_store.notes, DONE_NOTED));
    CHECK(t, nfx_str_is(notify_note(&g_store.notes, DONE_NOTED), k_note));
}

static void t_a_160_byte_cyrillic_note_arrives_in_its_parts(ctest_t *t) {
    const char *note = nfx_cyrillic(NOTIFY_NOTE_MAX / 2);
    nfx_reset(&g_store);
    CHECK_EQ_U64(t, nfx_open(&g_store, NOTIFY_KIND_CARD_GAP, NFX_NIGHT), 1);
    CHECK_EQ_U64(t, textparts_count(nfx_str(note)), 4);
    CHECK(t, nfx_close(&g_store, 1, note));
    CHECK(t, nfx_str_is(notify_note(&g_store.notes, 1), note));
    CHECK_EQ_U64(t, notify_note(&g_store.notes, 1).len, NOTIFY_NOTE_MAX);
}

static void t_bad_fields_are_refused_bad_field(ctest_t *t) {
    textparts_part_t part = nfx_part(DONE_NOTED, k_note, 0);
    CHECK(t, scene());
    part.len = 0;
    CHECK_EQ_U64(t, send_part(&part), NOTIFY_REJECT_BAD_FIELD);
    CHECK(t, refused_as(NOTIFY_REJECT_BAD_FIELD, DONE_NOTED));
    part = nfx_part(DONE_NOTED, k_note, 0);
    part.field = NOTIFY_FIELD_NOTE + 1;
    CHECK_EQ_U64(t, send_part(&part), NOTIFY_REJECT_BAD_FIELD);
    CHECK(t, refused_as(NOTIFY_REJECT_BAD_FIELD, DONE_NOTED));
    part = nfx_part(DONE_NOTED, k_note, 0);
    memset(part.owner, 0, sizeof part.owner);
    CHECK_EQ_U64(t, send_part(&part), NOTIFY_REJECT_BAD_FIELD);
    CHECK(t, refused_as(NOTIFY_REJECT_BAD_FIELD, 0));
    part = nfx_part(DONE_NOTED, k_note, 0);
    part.owner[8] = 1;
    CHECK_EQ_U64(t, send_part(&part), NOTIFY_REJECT_BAD_FIELD);
    CHECK(t, refused_as(NOTIFY_REJECT_BAD_FIELD, 0));
}

static void t_an_unreadable_part_is_refused_with_id_zero(ctest_t *t) {
    textparts_part_t part = nfx_part(DONE_NOTED, k_note, 0);
    ev_t input = nfx_ev(NOTIFY_PUT_NOTE, &part, sizeof part);
    CHECK(t, scene());
    input.h.ver = NOTIFY_TYPE_VERSION + 1;
    CHECK_EQ_U64(t, nfx_react(&g_store, &input), 1);
    CHECK_EQ_U64(t, nfx_rejected(nfx_fact(0)).reason, NOTIFY_REJECT_BAD_FIELD);
    CHECK_EQ_U64(t, nfx_rejected(nfx_fact(0)).id, 0);
}

static void t_each_state_problem_is_refused_in_check_order(ctest_t *t) {
    CHECK(t, scene());
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED + 1, k_note, 0), NOTIFY_REJECT_UNKNOWN);
    CHECK(t, refused_as(NOTIFY_REJECT_UNKNOWN, DONE_NOTED + 1));
    CHECK_EQ_U64(t, nfx_put(&g_store, OPEN_ONE, k_note, 0), NOTIFY_REJECT_NOT_DONE);
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_PLAIN, k_note, 0), NOTIFY_REJECT_NO_NOTE);
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED, k_note, 1), NOTIFY_REJECT_NOTE_ORDER);
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED, k_note, 0), NFX_ACCEPTED);
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED, k_note, 1), NFX_ACCEPTED);
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED, k_note, 0), NOTIFY_REJECT_NOTE_DONE);
    CHECK(t, refused_as(NOTIFY_REJECT_NOTE_DONE, DONE_NOTED));
    CHECK(t, nfx_str_is(notify_note(&g_store.notes, DONE_NOTED), k_note));
    CHECK_EQ_U64(t, g_store.records.n_rejected, 5);
}

static void t_the_first_failure_wins(ctest_t *t) {
    textparts_part_t part = nfx_part(DONE_NOTED + 1, k_note, 1);
    CHECK(t, scene());
    part.field = 0;
    CHECK_EQ_U64(t, send_part(&part), NOTIFY_REJECT_BAD_FIELD);
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED + 1, k_note, 1), NOTIFY_REJECT_UNKNOWN);
    CHECK_EQ_U64(t, nfx_put(&g_store, OPEN_ONE, k_note, 1), NOTIFY_REJECT_NOT_DONE);
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_PLAIN, k_note, 1), NOTIFY_REJECT_NO_NOTE);
}

static void t_a_part_of_another_split_is_out_of_order(ctest_t *t) {
    char longer[NOTE_BYTES * 2];
    CHECK(t, scene());
    memset(longer, 'x', sizeof longer - 1);
    longer[sizeof longer - 1] = 0;
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED, k_note, 0), NFX_ACCEPTED);
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED, longer, 1), NOTIFY_REJECT_NOTE_ORDER);
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED, k_note, 1), NFX_ACCEPTED);
}

static void t_a_note_longer_than_announced_is_refused_note_length(ctest_t *t) {
    char longer[NOTE_BYTES + 2];
    CHECK(t, scene());
    memset(longer, 'y', sizeof longer - 1);
    longer[sizeof longer - 1] = 0;
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED, longer, 0), NFX_ACCEPTED);
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED, longer, 1), NOTIFY_REJECT_NOTE_LENGTH);
    CHECK(t, refused_as(NOTIFY_REJECT_NOTE_LENGTH, DONE_NOTED));
    CHECK(t, !notify_note_complete(&g_store.notes, DONE_NOTED));
}

static void t_a_last_part_leaving_the_note_short_is_refused(ctest_t *t) {
    const char *shorter = "paid by transfer on 2026-12-04, after the bank holiday";
    CHECK(t, scene());
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED, shorter, 0), NFX_ACCEPTED);
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED, shorter, 1), NOTIFY_REJECT_NOTE_LENGTH);
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED, "short", 0), NOTIFY_REJECT_NOTE_LENGTH);
    CHECK(t, !notify_note_complete(&g_store.notes, DONE_NOTED));
}

static void t_part_zero_restarts_an_incomplete_note(ctest_t *t) {
    const char *other = "PAID BY TRANSFER ON 2026-12-04, AFTER THE BANK HOLIDAY ENDS.";
    CHECK(t, scene());
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED, k_note, 0), NFX_ACCEPTED);
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED, other, 0), NFX_ACCEPTED);
    CHECK_EQ_U64(t, nfx_put(&g_store, DONE_NOTED, other, 1), NFX_ACCEPTED);
    CHECK(t, nfx_str_is(notify_note(&g_store.notes, DONE_NOTED), other));
}

CTEST_SUITE("alerts_note",
    {"parts_in_order_complete_the_note", t_parts_in_order_complete_the_note},
    {"a_160_byte_cyrillic_note_arrives_in_its_parts", t_a_160_byte_cyrillic_note_arrives_in_its_parts},
    {"bad_fields_are_refused_bad_field", t_bad_fields_are_refused_bad_field},
    {"an_unreadable_part_is_refused_with_id_zero", t_an_unreadable_part_is_refused_with_id_zero},
    {"each_state_problem_is_refused_in_check_order", t_each_state_problem_is_refused_in_check_order},
    {"the_first_failure_wins", t_the_first_failure_wins},
    {"a_part_of_another_split_is_out_of_order", t_a_part_of_another_split_is_out_of_order},
    {"a_note_longer_than_announced_is_refused_note_length", t_a_note_longer_than_announced_is_refused_note_length},
    {"a_last_part_leaving_the_note_short_is_refused", t_a_last_part_leaving_the_note_short_is_refused},
    {"part_zero_restarts_an_incomplete_note", t_part_zero_restarts_an_incomplete_note})
