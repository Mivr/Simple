#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/notify/alerts/tests/nfx.h"

enum { FULL_NOTES = NOTIFY_NOTE_POOL / NOTIFY_NOTE_MAX, LAST_ROOM = NOTIFY_NOTE_POOL % NOTIFY_NOTE_MAX };

static nfx_store_t g_store;

static uint8_t send_done(const notify_done_t *done) {
    return nfx_send(&g_store, NOTIFY_MARK_DONE, done, sizeof *done);
}

static bool open_two(void) {
    nfx_reset(&g_store);
    if (nfx_open(&g_store, NOTIFY_KIND_INVOICE_UNPAID, 1) != 1) return false;
    return nfx_open(&g_store, NOTIFY_KIND_INVOICE_UNPAID, 2) == 2;
}

static void t_a_valid_mark_done_emits_done_with_the_command_payload(ctest_t *t) {
    notify_done_t done = nfx_done(2, 0);
    const notify_record_t *record;
    CHECK(t, open_two());
    CHECK_EQ_U64(t, send_done(&done), NFX_ACCEPTED);
    CHECK_EQ_U64(t, nfx_last()->h.type, NOTIFY_DONE);
    CHECK_EQ_MEM(t, nfx_last()->p.b, sizeof done, &done, sizeof done);
    record = notify_get(&g_store.records, 2);
    CHECK_EQ_U64(t, record->state, NOTIFY_STATE_DONE);
    CHECK_EQ_U64(t, record->done_by, NFX_PERSON);
    CHECK_EQ_I64(t, record->done_utc, NFX_NOW + 3600);
    CHECK_EQ_U64(t, notify_get(&g_store.records, 1)->state, NOTIFY_STATE_OPEN);
    CHECK_EQ_U64(t, notify_open_count(&g_store.records), 1);
}

static bool refused_as(uint8_t reason, uint32_t notification) {
    notify_rejected_t rejected = nfx_rejected(nfx_last());
    return rejected.reason == reason && rejected.id == notification && rejected.command == NOTIFY_MARK_DONE;
}

static void t_bad_fields_are_refused_bad_field(ctest_t *t) {
    notify_done_t done = nfx_done(0, 0);
    CHECK(t, open_two());
    CHECK_EQ_U64(t, send_done(&done), NOTIFY_REJECT_BAD_FIELD);
    done = nfx_done(1, 0);
    done.person = 0;
    CHECK_EQ_U64(t, send_done(&done), NOTIFY_REJECT_BAD_FIELD);
    CHECK(t, refused_as(NOTIFY_REJECT_BAD_FIELD, 1));
    done = nfx_done(1, 0);
    done.done_utc = 0;
    CHECK_EQ_U64(t, send_done(&done), NOTIFY_REJECT_BAD_FIELD);
    done.done_utc = -5;
    CHECK_EQ_U64(t, send_done(&done), NOTIFY_REJECT_BAD_FIELD);
    done = nfx_done(1, NOTIFY_NOTE_MAX + 1);
    CHECK_EQ_U64(t, send_done(&done), NOTIFY_REJECT_BAD_FIELD);
    CHECK_EQ_U64(t, g_store.records.n_rejected, 5);
    CHECK_EQ_U64(t, notify_open_count(&g_store.records), 2);
}

static void t_each_reserved_byte_of_mark_done_must_be_zero(ctest_t *t) {
    size_t position;
    CHECK(t, open_two());
    for (position = 0; position < sizeof(((notify_done_t *)0)->reserved); position++) {
        notify_done_t done = nfx_done(1, 0);
        done.reserved[position] = 1;
        CHECK_EQ_U64(t, send_done(&done), NOTIFY_REJECT_BAD_FIELD);
    }
}

static void t_an_unreadable_command_is_refused_with_id_zero(ctest_t *t) {
    notify_done_t done = nfx_done(1, 0);
    ev_t input = nfx_ev(NOTIFY_MARK_DONE, &done, sizeof done);
    notify_rejected_t rejected;
    CHECK(t, open_two());
    input.h.ver = NOTIFY_TYPE_VERSION + 1;
    CHECK_EQ_U64(t, nfx_react(&g_store, &input), 1);
    rejected = nfx_rejected(nfx_fact(0));
    CHECK_EQ_U64(t, rejected.reason, NOTIFY_REJECT_BAD_FIELD);
    CHECK_EQ_U64(t, rejected.id, 0);
    CHECK_EQ_U64(t, rejected.command, NOTIFY_MARK_DONE);
}

static void t_an_id_above_the_count_is_refused_unknown(ctest_t *t) {
    notify_done_t done = nfx_done(3, 0);
    CHECK(t, open_two());
    CHECK_EQ_U64(t, send_done(&done), NOTIFY_REJECT_UNKNOWN);
    CHECK(t, refused_as(NOTIFY_REJECT_UNKNOWN, 3));
}

static void t_the_first_failure_wins(ctest_t *t) {
    notify_done_t done = nfx_done(9, NOTIFY_NOTE_MAX + 1);
    CHECK(t, open_two());
    CHECK_EQ_U64(t, send_done(&done), NOTIFY_REJECT_BAD_FIELD);
    done = nfx_done(9, 0);
    CHECK_EQ_U64(t, send_done(&done), NOTIFY_REJECT_UNKNOWN);
}

static void t_marking_a_done_notification_again_emits_nothing(ctest_t *t) {
    notify_done_t again = nfx_done(1, 0);
    CHECK(t, open_two());
    CHECK_EQ_U64(t, nfx_mark(&g_store, 1, 0), NFX_ACCEPTED);
    again.person = NFX_PERSON + 1;
    again.note_len = 5;
    CHECK_EQ_U64(t, send_done(&again), NFX_NO_FACT);
    CHECK_EQ_U64(t, notify_get(&g_store.records, 1)->done_by, NFX_PERSON);
    CHECK_EQ_U64(t, notify_get(&g_store.records, 1)->note_len, 0);
}

static bool fill_the_pool(void) {
    uint32_t notification;
    nfx_reset(&g_store);
    for (notification = 1; notification <= FULL_NOTES + 2u; notification++) {
        if (nfx_open(&g_store, NOTIFY_KIND_INVOICE_UNPAID, notification) != notification) return false;
    }
    for (notification = 1; notification <= FULL_NOTES; notification++) {
        if (nfx_mark(&g_store, notification, NOTIFY_NOTE_MAX) != NFX_ACCEPTED) return false;
    }
    return notify_note_room(&g_store.notes) == LAST_ROOM;
}

static void t_a_note_of_exactly_the_room_left_is_accepted_and_one_more_refused(ctest_t *t) {
    notify_done_t done = nfx_done(FULL_NOTES + 1u, LAST_ROOM + 1u);
    CHECK(t, fill_the_pool());
    CHECK_EQ_U64(t, send_done(&done), NOTIFY_REJECT_NOTES_FULL);
    CHECK(t, refused_as(NOTIFY_REJECT_NOTES_FULL, FULL_NOTES + 1u));
    CHECK_EQ_U64(t, nfx_mark(&g_store, FULL_NOTES + 1u, LAST_ROOM), NFX_ACCEPTED);
    CHECK_EQ_U64(t, notify_note_room(&g_store.notes), 0);
    CHECK_EQ_U64(t, nfx_mark(&g_store, FULL_NOTES + 2u, 1), NOTIFY_REJECT_NOTES_FULL);
    CHECK_EQ_U64(t, nfx_mark(&g_store, FULL_NOTES + 2u, 0), NFX_ACCEPTED);
}

static void t_a_done_record_is_unchanged_before_the_room_is_checked(ctest_t *t) {
    CHECK(t, fill_the_pool());
    CHECK_EQ_U64(t, nfx_mark(&g_store, 1, NOTIFY_NOTE_MAX), NFX_NO_FACT);
}

CTEST_SUITE("alerts_done",
    {"a_valid_mark_done_emits_done_with_the_command_payload",
     t_a_valid_mark_done_emits_done_with_the_command_payload},
    {"bad_fields_are_refused_bad_field", t_bad_fields_are_refused_bad_field},
    {"each_reserved_byte_of_mark_done_must_be_zero", t_each_reserved_byte_of_mark_done_must_be_zero},
    {"an_unreadable_command_is_refused_with_id_zero", t_an_unreadable_command_is_refused_with_id_zero},
    {"an_id_above_the_count_is_refused_unknown", t_an_id_above_the_count_is_refused_unknown},
    {"the_first_failure_wins", t_the_first_failure_wins},
    {"marking_a_done_notification_again_emits_nothing", t_marking_a_done_notification_again_emits_nothing},
    {"a_note_of_exactly_the_room_left_is_accepted_and_one_more_refused",
     t_a_note_of_exactly_the_room_left_is_accepted_and_one_more_refused},
    {"a_done_record_is_unchanged_before_the_room_is_checked",
     t_a_done_record_is_unchanged_before_the_room_is_checked})
