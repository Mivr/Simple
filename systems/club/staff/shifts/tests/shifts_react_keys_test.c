#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifts/tests/sfx.h"

static sfx_world_t g_w;
static shifts_shift_t g_v[SHIFTS_PER_EVENT];

static uint8_t remove_reason(unsigned event, uint8_t position, uint8_t slot) {
    if (sfx_remove(&g_w, event, position, slot) != 1) return 0xFF;
    return sfx_reason(&g_w);
}

static unsigned note(unsigned event, uint8_t position, uint8_t slot, const char *text) {
    shifts_note_t n = sfx_note(event, position, slot, text);
    return sfx_send(&g_w, SHIFTS_PUT_NOTE, &n, sizeof n);
}

static core_str_t note_of(unsigned event, uint8_t position, uint8_t slot) {
    uint8_t id[CLUB_ID_BYTES];
    sfx_event_id(id, event);
    return shifts_note(&g_w.staff, id, position, slot);
}

static void t_remove_of_a_default_shift_leaves_a_tombstone(ctest_t *t) {
    shifts_row_set_t rs;
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, sfx_remove(&g_w, 1, SFX_BARMAN, 2), 1);
    CHECK_EQ_U64(t, sfx_fact_type(&g_w, 0), SHIFTS_ROW_SET);
    CHECK(t, ev_get(&g_w.facts[0], &shifts_types[11], &rs, sizeof rs));
    CHECK_EQ_U64(t, rs.row.flags, SHIFTS_ROW_REMOVED);
    CHECK_EQ_U64(t, sfx_view(&g_w, 1, g_v, SHIFTS_PER_EVENT), 2);
    CHECK_EQ_U64(t, g_v[0].slot, 1);
    CHECK_EQ_U64(t, g_v[1].position, SFX_HOST);
    CHECK_EQ_U64(t, remove_reason(1, SFX_BARMAN, 2), SHIFTS_REJECT_NO_SHIFT);
}

static void t_remove_of_an_added_shift_drops_its_row_and_frees_the_entry(ctest_t *t) {
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, sfx_add(&g_w, 2, SFX_DOOR, 0), 1);
    CHECK(t, sfx_entry(&g_w.staff, 2) != NULL);
    CHECK_EQ_U64(t, sfx_remove(&g_w, 2, SFX_DOOR, 1), 1);
    CHECK_EQ_U64(t, sfx_fact_type(&g_w, 0), SHIFTS_ROW_DROPPED);
    CHECK(t, sfx_entry(&g_w.staff, 2) == NULL);
    CHECK_EQ_U64(t, g_w.staff.n_events, 0);
}

static void t_remove_rejects_in_check_order(ctest_t *t) {
    shifts_key_t k = sfx_key(1, SFX_BARMAN, 1);
    shifts_rejected_t r;
    CHECK(t, sfx_scene(&g_w));
    k.reserved[1] = 1;
    CHECK_EQ_U64(t, sfx_send(&g_w, SHIFTS_REMOVE, &k, sizeof k), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, remove_reason(1, SFX_BARMAN, 0), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, remove_reason(9, SFX_BARMAN, 1), SHIFTS_REJECT_NO_EVENT);
    CHECK_EQ_U64(t, remove_reason(1, SFX_DOOR, 1), SHIFTS_REJECT_NO_SHIFT);
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_BARMAN, 1, SFX_ALEX), 1);
    CHECK_EQ_U64(t, remove_reason(1, SFX_BARMAN, 1), SHIFTS_REJECT_TAKEN);
    CHECK(t, sfx_rejection(&g_w, &r));
    CHECK_EQ_U64(t, r.person, SFX_ALEX);
    CHECK_EQ_U64(t, r.command, SHIFTS_REMOVE);
}

static void t_put_note_on_a_default_shift_writes_its_row_first(ctest_t *t) {
    core_str_t got;
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, note(1, SFX_HOST, 1, "brings the guest list"), 2);
    CHECK_EQ_U64(t, sfx_fact_type(&g_w, 0), SHIFTS_ROW_SET);
    CHECK_EQ_U64(t, sfx_fact_type(&g_w, 1), SHIFTS_NOTE_SET);
    got = note_of(1, SFX_HOST, 1);
    CHECK_EQ_MEM(t, got.ptr, got.len, "brings the guest list", 21);
    CHECK_EQ_U64(t, sfx_entry(&g_w.staff, 1)->n_rows, 1);
    CHECK_EQ_U64(t, sfx_view(&g_w, 1, g_v, SHIFTS_PER_EVENT), 3);
    CHECK_EQ_U64(t, note(1, SFX_HOST, 1, "brings the guest list"), 0);
    CHECK_EQ_U64(t, note(1, SFX_HOST, 1, "brings the list"), 1);
    CHECK_EQ_U64(t, sfx_fact_type(&g_w, 0), SHIFTS_NOTE_SET);
    CHECK_EQ_U64(t, note(1, SFX_HOST, 1, ""), 1);
    CHECK_EQ_U64(t, note_of(1, SFX_HOST, 1).len, 0);
    CHECK_EQ_U64(t, note(1, SFX_HOST, 1, ""), 0);
    CHECK_EQ_U64(t, note(1, SFX_BARMAN, 1, ""), 0);
}

static void t_put_note_rejects_in_check_order(ctest_t *t) {
    shifts_note_t n = sfx_note(9, SFX_HOST, 1, "\x01");
    CHECK(t, sfx_scene(&g_w));
    n.reserved[0] = 1;
    CHECK_EQ_U64(t, sfx_send(&g_w, SHIFTS_PUT_NOTE, &n, sizeof n), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, note(9, SFX_HOST, 0, "\x01"), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, note(9, 0, 1, "\x01"), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, note(9, SFX_HOST, 1, "\x01"), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, note(9, SFX_HOST, 1, "\xff"), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_BAD_TEXT);
    n = sfx_note(9, SFX_HOST, 1, "a");
    n.text[5] = 'x';
    CHECK_EQ_U64(t, sfx_send(&g_w, SHIFTS_PUT_NOTE, &n, sizeof n), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, note(9, SFX_HOST, 1, "fine"), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_NO_EVENT);
    CHECK_EQ_U64(t, note(1, SFX_DOOR, 1, "fine"), 1);
    CHECK_EQ_U64(t, sfx_reason(&g_w), SHIFTS_REJECT_NO_SHIFT);
}

static void t_a_full_52_byte_note_is_kept_whole(ctest_t *t) {
    const char *text = "0123456789012345678901234567890123456789012345678901";
    core_str_t got;
    CHECK(t, sfx_scene(&g_w));
    CHECK_EQ_U64(t, sfx_assign(&g_w, 1, SFX_BARMAN, 1, SFX_ALEX), 1);
    CHECK_EQ_U64(t, note(1, SFX_BARMAN, 1, text), 1);
    got = note_of(1, SFX_BARMAN, 1);
    CHECK_EQ_MEM(t, got.ptr, got.len, text, 52);
}

CTEST_SUITE("shifts_react_keys",
    {"remove_of_a_default_shift_leaves_a_tombstone", t_remove_of_a_default_shift_leaves_a_tombstone},
    {"remove_of_an_added_shift_drops_its_row_and_frees_the_entry",
     t_remove_of_an_added_shift_drops_its_row_and_frees_the_entry},
    {"remove_rejects_in_check_order", t_remove_rejects_in_check_order},
    {"put_note_on_a_default_shift_writes_its_row_first", t_put_note_on_a_default_shift_writes_its_row_first},
    {"put_note_rejects_in_check_order", t_put_note_rejects_in_check_order},
    {"a_full_52_byte_note_is_kept_whole", t_a_full_52_byte_note_is_kept_whole})
