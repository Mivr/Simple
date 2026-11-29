#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifts/tests/sfx.h"

static shifts_slice_t g_s, g_once;

static shifts_row_set_t row_set(unsigned event, uint8_t position, uint8_t slot, uint8_t flags, uint32_t person) {
    shifts_row_set_t rs;
    memset(&rs, 0, sizeof rs);
    sfx_event_id(rs.event, event);
    rs.row.position = position;
    rs.row.slot = slot;
    rs.row.flags = flags;
    rs.row.person = person;
    rs.row.pay_cents = SHIFTS_NO_PAY;
    return rs;
}

static void fold_row(unsigned event, uint8_t position, uint8_t slot, uint8_t flags, uint32_t person) {
    shifts_row_set_t rs = row_set(event, position, slot, flags, person);
    sfx_fold(&g_s, SHIFTS_ROW_SET, &rs, sizeof rs);
}

static void fold_note(unsigned event, uint8_t position, uint8_t slot, const char *text) {
    shifts_note_t n = sfx_note(event, position, slot, text);
    sfx_fold(&g_s, SHIFTS_NOTE_SET, &n, sizeof n);
}

static void fold_drop(unsigned event, uint8_t position, uint8_t slot) {
    shifts_key_t k = sfx_key(event, position, slot);
    sfx_fold(&g_s, SHIFTS_ROW_DROPPED, &k, sizeof k);
}

static void fold_defaults(unsigned series, const shifts_line_t *lines, uint8_t n, int64_t since) {
    shifts_stage_t st = sfx_stage(series, 0, n, lines, n);
    shifts_commit_t c = sfx_commit(series, n, since);
    sfx_fold(&g_s, SHIFTS_DEFAULTS_STAGED, &st, sizeof st);
    sfx_fold(&g_s, SHIFTS_DEFAULTS_SET, &c, sizeof c);
}

static void fold_positions(void) {
    shifts_position_t a = sfx_position(SFX_BARMAN, "barman", 7000), b = sfx_position(SFX_HOST, "host", 6500);
    sfx_fold(&g_s, SHIFTS_POSITION_SET, &a, sizeof a);
    sfx_fold(&g_s, SHIFTS_POSITION_SET, &b, sizeof b);
}

static void t_position_set_overwrites_its_slot_and_counts_bad_ids(ctest_t *t) {
    shifts_position_t p = sfx_position(3, "door", 6000), zero = sfx_position(0, "x", 1), big = sfx_position(33, "y", 1);
    memset(&g_s, 0, sizeof g_s);
    sfx_fold(&g_s, SHIFTS_POSITION_SET, &p, sizeof p);
    CHECK_EQ_MEM(t, &g_s.position[2], sizeof p, &p, sizeof p);
    p.pay_cents = 6100;
    sfx_fold(&g_s, SHIFTS_POSITION_SET, &p, sizeof p);
    CHECK_EQ_I64(t, g_s.position[2].pay_cents, 6100);
    sfx_fold(&g_s, SHIFTS_POSITION_SET, &zero, sizeof zero);
    sfx_fold(&g_s, SHIFTS_POSITION_SET, &big, sizeof big);
    CHECK_EQ_U64(t, g_s.n_unapplied, 2);
    CHECK_EQ_U64(t, g_s.position[0].id, 0);
}

static void t_defaults_staged_restarts_on_first_zero_or_another_series(ctest_t *t) {
    shifts_line_t l[2] = {sfx_line(1, 2, -60, 60), sfx_line(2, 1, 0, 0)};
    shifts_stage_t a = sfx_stage(5, 0, 10, l, 2), b = sfx_stage(5, 8, 10, l, 2), other = sfx_stage(6, 8, 10, l, 1);
    shifts_stage_t bad = sfx_stage(5, 9, 10, l, 2);
    memset(&g_s, 0, sizeof g_s);
    sfx_fold(&g_s, SHIFTS_DEFAULTS_STAGED, &a, sizeof a);
    sfx_fold(&g_s, SHIFTS_DEFAULTS_STAGED, &b, sizeof b);
    CHECK_EQ_U64(t, g_s.staging.have, 0x303);
    CHECK_EQ_U64(t, g_s.staging.total, 10);
    CHECK_EQ_MEM(t, &g_s.staging.line[8], sizeof l, l, sizeof l);
    sfx_fold(&g_s, SHIFTS_DEFAULTS_STAGED, &a, sizeof a);
    CHECK_EQ_U64(t, g_s.staging.have, 0x003);
    sfx_fold(&g_s, SHIFTS_DEFAULTS_STAGED, &other, sizeof other);
    CHECK_EQ_U64(t, g_s.staging.have, 0x100);
    CHECK_EQ_MEM(t, g_s.staging.series, CLUB_ID_BYTES, other.series, CLUB_ID_BYTES);
    sfx_fold(&g_s, SHIFTS_DEFAULTS_STAGED, &bad, sizeof bad);
    CHECK_EQ_U64(t, g_s.n_unapplied, 1);
}

static void t_defaults_set_claims_keeps_since_and_frees_on_zero(ctest_t *t) {
    shifts_line_t l[2] = {sfx_line(1, 2, -60, 60), sfx_line(2, 3, 0, 0)};
    shifts_commit_t clear = sfx_commit(5, 0, 0), stale = sfx_commit(7, 2, 0);
    memset(&g_s, 0, sizeof g_s);
    fold_defaults(5, l, 2, 1000);
    CHECK_EQ_U64(t, g_s.n_series, 1);
    CHECK_EQ_I64(t, g_s.series[0].since_utc, 1000);
    CHECK_EQ_U64(t, g_s.series[0].n_lines, 2);
    CHECK_EQ_U64(t, g_s.series[0].n_heads, 5);
    fold_defaults(5, l, 1, 2000);
    CHECK_EQ_I64(t, g_s.series[0].since_utc, 1000);
    CHECK_EQ_U64(t, g_s.series[0].n_heads, 2);
    CHECK_EQ_U64(t, g_s.series[0].line[1].count, 0);
    sfx_fold(&g_s, SHIFTS_DEFAULTS_SET, &stale, sizeof stale);
    CHECK_EQ_U64(t, g_s.n_unapplied, 1);
    sfx_fold(&g_s, SHIFTS_DEFAULTS_SET, &clear, sizeof clear);
    CHECK_EQ_U64(t, g_s.n_series, 0);
    CHECK(t, shifts_defaults(&g_s, clear.series) == NULL);
    fold_defaults(5, l, 2, 3000);
    CHECK_EQ_I64(t, g_s.series[0].since_utc, 3000);
}

static void t_row_set_claims_an_entry_replaces_by_key_and_appends(ctest_t *t) {
    const shifts_entry_t *e;
    memset(&g_s, 0, sizeof g_s);
    fold_row(1, 1, 1, 0, 12);
    e = sfx_entry(&g_s, 1);
    CHECK(t, e != NULL && e->state == SHIFTS_ENTRY_OPEN);
    CHECK_EQ_U64(t, g_s.n_events, 1);
    fold_row(1, 2, 1, SHIFTS_ROW_ADDED, 0);
    fold_row(1, 1, 1, 0, 30);
    CHECK_EQ_U64(t, e->n_rows, 2);
    CHECK_EQ_U64(t, e->row[0].person, 30);
    CHECK_EQ_U64(t, e->row[1].flags, SHIFTS_ROW_ADDED);
    fold_row(1, 0, 1, 0, 0);
    fold_row(1, 1, 0, 0, 0);
    CHECK_EQ_U64(t, g_s.n_unapplied, 2);
}

static void t_row_set_of_a_17th_key_is_unapplied(ctest_t *t) {
    uint8_t slot;
    memset(&g_s, 0, sizeof g_s);
    for (slot = 1; slot <= SHIFTS_PER_EVENT; slot++) fold_row(1, 1, slot, SHIFTS_ROW_ADDED, 0);
    CHECK_EQ_U64(t, sfx_entry(&g_s, 1)->n_rows, SHIFTS_PER_EVENT);
    CHECK_EQ_U64(t, g_s.n_unapplied, 0);
    fold_row(1, 1, 17, SHIFTS_ROW_ADDED, 0);
    CHECK_EQ_U64(t, g_s.n_unapplied, 1);
}

static void t_a_removed_row_drops_the_note_of_its_key(ctest_t *t) {
    memset(&g_s, 0, sizeof g_s);
    fold_row(1, 1, 1, 0, 0);
    fold_note(1, 1, 1, "bring the keys");
    CHECK_EQ_U64(t, g_s.n_notes, 1);
    fold_row(1, 1, 1, SHIFTS_ROW_REMOVED, 0);
    CHECK_EQ_U64(t, g_s.n_notes, 0);
    CHECK_EQ_U64(t, shifts_note(&g_s, g_s.event[0].id, 1, 1).len, 0);
}

static void t_row_dropped_keeps_order_and_frees_the_open_entry_with_its_notes(ctest_t *t) {
    const shifts_entry_t *e;
    memset(&g_s, 0, sizeof g_s);
    fold_row(1, 1, 1, SHIFTS_ROW_ADDED, 0);
    fold_row(1, 1, 2, SHIFTS_ROW_ADDED, 0);
    fold_row(1, 2, 1, SHIFTS_ROW_ADDED, 0);
    fold_note(1, 2, 1, "late start");
    fold_note(1, 1, 2, "early start");
    e = sfx_entry(&g_s, 1);
    fold_drop(1, 1, 2);
    CHECK_EQ_U64(t, e->n_rows, 2);
    CHECK_EQ_U64(t, e->row[1].position, 2);
    CHECK_EQ_U64(t, e->row[2].position, 0);
    CHECK_EQ_U64(t, g_s.n_notes, 1);
    fold_drop(1, 1, 2);
    fold_drop(9, 1, 1);
    CHECK_EQ_U64(t, g_s.n_unapplied, 0);
    fold_drop(1, 1, 1);
    fold_drop(1, 2, 1);
    CHECK(t, sfx_entry(&g_s, 1) == NULL);
    CHECK_EQ_U64(t, g_s.n_events, 0);
    CHECK_EQ_U64(t, g_s.n_notes, 0);
}

static void t_note_set_claims_overwrites_and_clears(ctest_t *t) {
    shifts_note_t bad = sfx_note(1, 0, 1, "x");
    core_str_t got;
    memset(&g_s, 0, sizeof g_s);
    fold_note(1, 1, 1, "first");
    fold_note(1, 1, 1, "second");
    got = shifts_note(&g_s, g_s.note[0].event, 1, 1);
    CHECK_EQ_U64(t, g_s.n_notes, 1);
    CHECK_EQ_MEM(t, got.ptr, got.len, "second", 6);
    fold_note(1, 1, 1, "");
    CHECK_EQ_U64(t, g_s.n_notes, 0);
    fold_note(1, 1, 1, "");
    sfx_fold(&g_s, SHIFTS_NOTE_SET, &bad, sizeof bad);
    CHECK_EQ_U64(t, g_s.n_unapplied, 1);
}

static shifts_frozen_t frozen(unsigned event, unsigned series, int64_t start, int64_t end) {
    shifts_frozen_t f;
    memset(&f, 0, sizeof f);
    sfx_event_id(f.event, event);
    if (series != 0) sfx_series_id(f.series, series);
    f.start_utc = start;
    f.end_utc = end;
    return f;
}

static void t_event_frozen_copies_the_view_with_times_and_pay_fixed(ctest_t *t) {
    shifts_line_t l[2] = {sfx_line(SFX_HOST, 1, -30, 0), sfx_line(SFX_BARMAN, 2, -60, 60)};
    shifts_frozen_t f = frozen(1, 5, 50000, 60000);
    const shifts_entry_t *e;
    memset(&g_s, 0, sizeof g_s);
    fold_positions();
    fold_defaults(5, l, 2, 0);
    fold_row(1, SFX_BARMAN, 2, 0, 12);
    fold_note(1, SFX_BARMAN, 2, "till close");
    sfx_fold(&g_s, SHIFTS_EVENT_FROZEN, &f, sizeof f);
    e = sfx_entry(&g_s, 1);
    CHECK(t, e != NULL && e->state == SHIFTS_ENTRY_FROZEN);
    CHECK_EQ_I64(t, e->start_utc, 50000);
    CHECK_EQ_U64(t, e->n_rows, 3);
    CHECK_EQ_U64(t, e->row[0].position, SFX_BARMAN);
    CHECK_EQ_U64(t, e->row[1].person, 12);
    CHECK_EQ_U64(t, e->row[1].flags, SHIFTS_ROW_TIMES_FIXED | SHIFTS_ROW_PAY_FIXED);
    CHECK_EQ_I64(t, e->row[1].start_offset, -60);
    CHECK_EQ_I64(t, e->row[2].pay_cents, 6500);
    CHECK_EQ_U64(t, g_s.n_notes, 1);
}

static void t_event_frozen_leaves_a_started_entry_and_drops_notes_of_gone_keys(ctest_t *t) {
    shifts_frozen_t f = frozen(1, 0, 50000, 60000), again = frozen(1, 0, 70000, 80000);
    memset(&g_s, 0, sizeof g_s);
    fold_positions();
    fold_row(1, SFX_HOST, 1, 0, 0);
    fold_note(1, SFX_HOST, 1, "hidden overlay");
    fold_row(1, SFX_BARMAN, 1, SHIFTS_ROW_ADDED, 0);
    sfx_fold(&g_s, SHIFTS_EVENT_FROZEN, &f, sizeof f);
    CHECK_EQ_U64(t, sfx_entry(&g_s, 1)->n_rows, 1);
    CHECK_EQ_U64(t, sfx_entry(&g_s, 1)->row[0].flags,
                 SHIFTS_ROW_ADDED | SHIFTS_ROW_TIMES_FIXED | SHIFTS_ROW_PAY_FIXED);
    CHECK_EQ_U64(t, g_s.n_notes, 0);
    memcpy(&g_once, &g_s, sizeof g_s);
    sfx_fold(&g_s, SHIFTS_EVENT_FROZEN, &again, sizeof again);
    CHECK_EQ_MEM(t, &g_s, sizeof g_s, &g_once, sizeof g_once);
}

static void t_frozen_and_defaults_set_without_room_are_unapplied(ctest_t *t) {
    shifts_line_t l[1] = {sfx_line(SFX_HOST, 1, 0, 0)};
    shifts_frozen_t f = frozen(5000, 0, 1, 2);
    unsigned i;
    memset(&g_s, 0, sizeof g_s);
    for (i = 0; i < SHIFTS_EVENTS_CAP; i++) fold_row(1000 + i, 1, 1, SHIFTS_ROW_ADDED, 0);
    sfx_fold(&g_s, SHIFTS_EVENT_FROZEN, &f, sizeof f);
    CHECK_EQ_U64(t, g_s.n_unapplied, 1);
    CHECK(t, sfx_entry(&g_s, 5000) == NULL);
    for (i = 1; i <= SHIFTS_SERIES_CAP; i++) fold_defaults(i, l, 1, 0);
    CHECK_EQ_U64(t, g_s.n_series, SHIFTS_SERIES_CAP);
    fold_defaults(SHIFTS_SERIES_CAP + 1, l, 1, 0);
    CHECK_EQ_U64(t, g_s.n_unapplied, 2);
}

static void t_rejected_counts_and_other_input_changes_nothing(ctest_t *t) {
    shifts_rejected_t r;
    shifts_position_t p = sfx_position(1, "barman", 1);
    ev_t wrong = sfx_ev(SHIFTS_POSITION_SET, &p, sizeof p), cmd = sfx_ev(SHIFTS_PUT_POSITION, &p, sizeof p);
    memset(&r, 0, sizeof r);
    memset(&g_s, 0, sizeof g_s);
    sfx_fold(&g_s, SHIFTS_REJECTED, &r, sizeof r);
    sfx_fold(&g_s, SHIFTS_REJECTED, &r, sizeof r);
    CHECK_EQ_U64(t, g_s.n_rejected, 2);
    memcpy(&g_once, &g_s, sizeof g_s);
    wrong.h.ver = 2;
    shifts_fold(&g_s, &wrong);
    shifts_fold(&g_s, &cmd);
    shifts_fold(&g_s, NULL);
    shifts_fold(NULL, &cmd);
    CHECK_EQ_MEM(t, &g_s, sizeof g_s, &g_once, sizeof g_once);
}

static shifts_slice_t g_base;

static void base_state(void) {
    shifts_line_t l[2] = {sfx_line(SFX_HOST, 1, -30, 0), sfx_line(SFX_BARMAN, 2, -60, 60)};
    memset(&g_s, 0, sizeof g_s);
    fold_positions();
    fold_defaults(5, l, 2, 0);
    fold_row(1, SFX_BARMAN, 1, 0, 12);
    fold_row(2, SFX_HOST, 4, SHIFTS_ROW_ADDED, 0);
    fold_note(1, SFX_BARMAN, 1, "keys");
    memcpy(&g_base, &g_s, sizeof g_s);
}

static bool twice_equals_once(uint16_t type, const void *payload, size_t n) {
    ev_t e = sfx_ev(type, payload, n);
    memcpy(&g_once, &g_base, sizeof g_base);
    shifts_fold(&g_once, &e);
    memcpy(&g_s, &g_base, sizeof g_base);
    shifts_fold(&g_s, &e);
    shifts_fold(&g_s, &e);
    return memcmp(&g_s, &g_once, sizeof g_s) == 0 && memcmp(&g_once, &g_base, sizeof g_base) != 0;
}

static void t_each_state_fact_twice_gives_the_bytes_of_once(ctest_t *t) {
    shifts_line_t l[1] = {sfx_line(SFX_HOST, 3, 0, 0)};
    shifts_position_t p = sfx_position(SFX_HOST, "hostess", 6600);
    shifts_stage_t st = sfx_stage(6, 0, 1, l, 1);
    shifts_commit_t clear = sfx_commit(5, 0, 0);
    shifts_row_set_t rs = row_set(1, SFX_BARMAN, 2, SHIFTS_ROW_REMOVED, 0);
    shifts_key_t k = sfx_key(2, SFX_HOST, 4);
    shifts_note_t n = sfx_note(1, SFX_BARMAN, 1, "spare keys"), empty = sfx_note(1, SFX_BARMAN, 1, "");
    shifts_frozen_t f = frozen(1, 5, 50000, 60000);
    base_state();
    CHECK(t, twice_equals_once(SHIFTS_POSITION_SET, &p, sizeof p));
    CHECK(t, twice_equals_once(SHIFTS_DEFAULTS_STAGED, &st, sizeof st));
    CHECK(t, twice_equals_once(SHIFTS_DEFAULTS_SET, &clear, sizeof clear));
    CHECK(t, twice_equals_once(SHIFTS_ROW_SET, &rs, sizeof rs));
    CHECK(t, twice_equals_once(SHIFTS_ROW_DROPPED, &k, sizeof k));
    CHECK(t, twice_equals_once(SHIFTS_NOTE_SET, &n, sizeof n));
    CHECK(t, twice_equals_once(SHIFTS_NOTE_SET, &empty, sizeof empty));
    CHECK(t, twice_equals_once(SHIFTS_EVENT_FROZEN, &f, sizeof f));
}

static void t_defaults_set_twice_gives_the_bytes_of_once(ctest_t *t) {
    shifts_line_t l[1] = {sfx_line(SFX_HOST, 3, 0, 0)};
    shifts_stage_t st = sfx_stage(6, 0, 1, l, 1);
    shifts_commit_t c = sfx_commit(6, 1, 777);
    base_state();
    sfx_fold(&g_base, SHIFTS_DEFAULTS_STAGED, &st, sizeof st);
    CHECK(t, twice_equals_once(SHIFTS_DEFAULTS_SET, &c, sizeof c));
    CHECK_EQ_U64(t, g_s.n_series, 2);
    CHECK_EQ_I64(t, shifts_defaults(&g_s, c.series)->since_utc, 777);
}

CTEST_SUITE("shifts_fold",
    {"each_state_fact_twice_gives_the_bytes_of_once", t_each_state_fact_twice_gives_the_bytes_of_once},
    {"defaults_set_twice_gives_the_bytes_of_once", t_defaults_set_twice_gives_the_bytes_of_once},
    {"position_set_overwrites_its_slot_and_counts_bad_ids", t_position_set_overwrites_its_slot_and_counts_bad_ids},
    {"defaults_staged_restarts_on_first_zero_or_another_series",
     t_defaults_staged_restarts_on_first_zero_or_another_series},
    {"defaults_set_claims_keeps_since_and_frees_on_zero", t_defaults_set_claims_keeps_since_and_frees_on_zero},
    {"row_set_claims_an_entry_replaces_by_key_and_appends", t_row_set_claims_an_entry_replaces_by_key_and_appends},
    {"row_set_of_a_17th_key_is_unapplied", t_row_set_of_a_17th_key_is_unapplied},
    {"a_removed_row_drops_the_note_of_its_key", t_a_removed_row_drops_the_note_of_its_key},
    {"row_dropped_keeps_order_and_frees_the_open_entry_with_its_notes",
     t_row_dropped_keeps_order_and_frees_the_open_entry_with_its_notes},
    {"note_set_claims_overwrites_and_clears", t_note_set_claims_overwrites_and_clears},
    {"event_frozen_copies_the_view_with_times_and_pay_fixed", t_event_frozen_copies_the_view_with_times_and_pay_fixed},
    {"event_frozen_leaves_a_started_entry_and_drops_notes_of_gone_keys",
     t_event_frozen_leaves_a_started_entry_and_drops_notes_of_gone_keys},
    {"frozen_and_defaults_set_without_room_are_unapplied", t_frozen_and_defaults_set_without_room_are_unapplied},
    {"rejected_counts_and_other_input_changes_nothing", t_rejected_counts_and_other_input_changes_nothing})
