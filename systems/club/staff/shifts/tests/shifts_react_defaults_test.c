#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/shifts/tests/sfx.h"

static sfx_world_t g_w;

static uint8_t put_position(shifts_position_t p) {
    if (sfx_send(&g_w, SHIFTS_PUT_POSITION, &p, sizeof p) != 1) return 0xFF;
    return sfx_reason(&g_w);
}

static shifts_stage_t g_st;
static ev_t g_out[2];

static uint8_t stage_it(const shifts_stage_t *st) {
    if (sfx_send(&g_w, SHIFTS_STAGE_DEFAULTS, st, sizeof *st) != 1) return 0xFF;
    return sfx_reason(&g_w);
}

static uint8_t stage(unsigned series, uint8_t first, uint8_t total, const shifts_line_t *lines, uint8_t n) {
    g_st = sfx_stage(series, first, total, lines, n);
    return stage_it(&g_st);
}

static uint8_t commit_it(const shifts_commit_t *c) {
    if (sfx_send(&g_w, SHIFTS_COMMIT_DEFAULTS, c, sizeof *c) != 1) return 0xFF;
    return sfx_reason(&g_w);
}

static uint8_t commit(unsigned series, uint8_t total) {
    shifts_commit_t c = sfx_commit(series, total, 0);
    return commit_it(&c);
}

static void t_put_position_adds_at_the_lowest_free_id(ctest_t *t) {
    shifts_position_t p;
    sfx_reset(&g_w);
    CHECK_EQ_U64(t, put_position(sfx_position(0, "barman", 7000)), 0);
    CHECK_EQ_U64(t, sfx_fact_type(&g_w, 0), SHIFTS_POSITION_SET);
    CHECK(t, ev_get(&g_w.facts[0], &shifts_types[8], &p, sizeof p));
    CHECK_EQ_U64(t, p.id, 1);
    CHECK_EQ_U64(t, g_w.facts[0].h.corr, 7);
    CHECK_EQ_U64(t, g_w.facts[0].h.mono_ms, 900);
    CHECK_EQ_U64(t, put_position(sfx_position(0, "host", SHIFTS_NO_PAY)), 0);
    CHECK_EQ_U64(t, shifts_position_by_name(&g_w.staff, core_str_from_cstr("HOST")), 2);
    CHECK_EQ_I64(t, shifts_position(&g_w.staff, 2)->pay_cents, SHIFTS_NO_PAY);
}

static void t_put_position_changes_a_set_id_and_is_silent_when_identical(ctest_t *t) {
    shifts_position_t p = sfx_position(1, "Barman", 7500);
    sfx_reset(&g_w);
    CHECK(t, sfx_positions(&g_w));
    CHECK_EQ_U64(t, put_position(p), 0);
    CHECK_EQ_I64(t, shifts_position(&g_w.staff, 1)->pay_cents, 7500);
    CHECK_EQ_U64(t, sfx_send(&g_w, SHIFTS_PUT_POSITION, &p, sizeof p), 0);
    CHECK_EQ_U64(t, put_position(sfx_position(1, "bar staff", 7500)), 0);
    CHECK_EQ_U64(t, shifts_position_by_name(&g_w.staff, core_str_from_cstr("bar staff")), 1);
    CHECK_EQ_U64(t, shifts_position_by_name(&g_w.staff, core_str_from_cstr("barman")), 0);
}

static void t_put_position_rejects_in_check_order(ctest_t *t) {
    shifts_position_t p = sfx_position(1, " x", -2);
    shifts_rejected_t r;
    sfx_reset(&g_w);
    CHECK(t, sfx_positions(&g_w));
    p.reserved[1] = 1;
    CHECK_EQ_U64(t, put_position(p), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, put_position(sfx_position(33, " x", -2)), SHIFTS_REJECT_NO_POSITION);
    CHECK(t, sfx_rejection(&g_w, &r));
    CHECK_EQ_U64(t, r.id[0], 33);
    CHECK_EQ_U64(t, r.command, SHIFTS_PUT_POSITION);
    CHECK_EQ_U64(t, put_position(sfx_position(9, "x", 1)), SHIFTS_REJECT_NO_POSITION);
    CHECK_EQ_U64(t, put_position(sfx_position(1, " x", -2)), SHIFTS_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, put_position(sfx_position(1, "x", -2)), SHIFTS_REJECT_BAD_PAY);
    CHECK_EQ_U64(t, put_position(sfx_position(1, "x", SHIFTS_PAY_MAX_CENTS + 1)), SHIFTS_REJECT_BAD_PAY);
    CHECK_EQ_U64(t, put_position(sfx_position(1, "HOST", 1)), SHIFTS_REJECT_NAME_TAKEN);
    CHECK_EQ_U64(t, put_position(sfx_position(0, "Door", 1)), SHIFTS_REJECT_NAME_TAKEN);
    CHECK_EQ_U64(t, g_w.staff.n_rejected, 8);
}

static void t_a_position_name_follows_the_text_rules(ctest_t *t) {
    shifts_position_t p = sfx_position(0, "", 1);
    sfx_reset(&g_w);
    CHECK_EQ_U64(t, put_position(p), SHIFTS_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, put_position(sfx_position(0, "bar ", 1)), SHIFTS_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, put_position(sfx_position(0, "bar|man", 1)), SHIFTS_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, put_position(sfx_position(0, "bar\tman", 1)), SHIFTS_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, put_position(sfx_position(0, "bar\x7fman", 1)), SHIFTS_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, put_position(sfx_position(0, "\xc0\xaf", 1)), SHIFTS_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, put_position(sfx_position(0, "\xed\xa0\x80", 1)), SHIFTS_REJECT_BAD_TEXT);
    p = sfx_position(0, "a", 1);
    p.name[2] = 'b';
    CHECK_EQ_U64(t, put_position(p), SHIFTS_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, put_position(sfx_position(0, "garderobe \xc3\xa9t\xc3\xa9 crew 24b", 1)), 0);
    CHECK_EQ_U64(t, shifts_position(&g_w.staff, 1)->name[23], 'b');
}

static void t_stage_defaults_emits_once_and_then_nothing(ctest_t *t) {
    shifts_line_t l[2] = {sfx_line(SFX_BARMAN, 2, -60, 60), sfx_line(SFX_HOST, 1, -30, 0)};
    shifts_stage_t st = sfx_stage(3, 0, 2, l, 2);
    sfx_reset(&g_w);
    CHECK(t, sfx_positions(&g_w));
    CHECK_EQ_U64(t, stage_it(&st), 0);
    CHECK_EQ_U64(t, sfx_fact_type(&g_w, 0), SHIFTS_DEFAULTS_STAGED);
    CHECK_EQ_U64(t, g_w.staff.staging.have, 3);
    CHECK_EQ_U64(t, sfx_send(&g_w, SHIFTS_STAGE_DEFAULTS, &st, sizeof st), 0);
}

static shifts_stage_t staged(uint8_t first, uint8_t total, uint8_t n) {
    shifts_line_t l[8];
    unsigned i;
    for (i = 0; i < 8; i++) l[i] = sfx_line(SFX_BARMAN, 1, 0, 0);
    return sfx_stage(3, first, total, l, n);
}

static uint8_t stage_staged(uint8_t first, uint8_t total, uint8_t n) {
    g_st = staged(first, total, n);
    return stage_it(&g_st);
}

static void t_stage_defaults_rejects_a_malformed_shape(ctest_t *t) {
    shifts_stage_t st = staged(0, 2, 2);
    sfx_reset(&g_w);
    CHECK(t, sfx_positions(&g_w));
    st.reserved = 1;
    CHECK_EQ_U64(t, stage_it(&st), SHIFTS_REJECT_MALFORMED);
    st = staged(0, 2, 2);
    st.reserved2[3] = 1;
    CHECK_EQ_U64(t, stage_it(&st), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, stage_staged(0, 2, 0), SHIFTS_REJECT_MALFORMED);
    st = staged(0, 12, 8);
    st.n = 9;
    CHECK_EQ_U64(t, stage_it(&st), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, stage_staged(0, 0, 1), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, stage_staged(0, 13, 1), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, stage_staged(8, 9, 2), SHIFTS_REJECT_MALFORMED);
    st = staged(0, 2, 2);
    st.line[2] = sfx_line(SFX_BARMAN, 1, 0, 0);
    CHECK_EQ_U64(t, stage_it(&st), SHIFTS_REJECT_MALFORMED);
}

static void t_stage_defaults_rejects_lines_in_check_order(ctest_t *t) {
    shifts_line_t l[3] = {sfx_line(SFX_BARMAN, 13, 0, 1441), sfx_line(9, 0, 0, 0), sfx_line(SFX_HOST, 1, 0, 0)};
    shifts_rejected_t r;
    sfx_reset(&g_w);
    CHECK(t, sfx_positions(&g_w));
    CHECK_EQ_U64(t, stage(3, 0, 3, l, 3), SHIFTS_REJECT_NO_POSITION);
    CHECK(t, sfx_rejection(&g_w, &r));
    CHECK_EQ_U64(t, r.position, 9);
    l[1].position = SFX_HOST;
    CHECK_EQ_U64(t, stage(3, 0, 3, l, 3), SHIFTS_REJECT_BAD_DEFAULTS);
    l[0].count = 1;
    CHECK_EQ_U64(t, stage(3, 0, 3, l, 3), SHIFTS_REJECT_BAD_DEFAULTS);
    l[1].count = 1;
    CHECK_EQ_U64(t, stage(3, 0, 3, l, 3), SHIFTS_REJECT_BAD_TIME);
    l[0].end_offset = 1440;
    l[2].start_offset = -1441;
    CHECK_EQ_U64(t, stage(3, 0, 3, l, 3), SHIFTS_REJECT_BAD_TIME);
    l[2].start_offset = -1440;
    CHECK_EQ_U64(t, stage(3, 0, 3, l, 3), 0);
}

static void prepared(void) {
    sfx_reset(&g_w);
    (void)sfx_positions(&g_w);
    (void)sfx_calendar_series(&g_w, 3, "Velvet Nights");
}

static void t_commit_defaults_sets_and_then_changes_nothing(ctest_t *t) {
    shifts_line_t l[1] = {sfx_line(SFX_BARMAN, 2, -60, 60)};
    shifts_commit_t c = sfx_commit(3, 1, 5000);
    prepared();
    CHECK_EQ_U64(t, stage(3, 0, 1, l, 1), 0);
    CHECK_EQ_U64(t, commit_it(&c), 0);
    CHECK_EQ_U64(t, sfx_fact_type(&g_w, 0), SHIFTS_DEFAULTS_SET);
    CHECK_EQ_U64(t, shifts_defaults(&g_w.staff, c.series)->n_heads, 2);
    CHECK_EQ_U64(t, sfx_send(&g_w, SHIFTS_COMMIT_DEFAULTS, &c, sizeof c), 0);
    c.total = 0;
    CHECK_EQ_U64(t, commit_it(&c), 0);
    CHECK(t, shifts_defaults(&g_w.staff, c.series) == NULL);
    CHECK_EQ_U64(t, sfx_send(&g_w, SHIFTS_COMMIT_DEFAULTS, &c, sizeof c), 0);
}

static void t_commit_defaults_rejects_in_check_order(ctest_t *t) {
    shifts_line_t l[2] = {sfx_line(SFX_BARMAN, 7, 0, 0), sfx_line(SFX_HOST, 6, 0, 0)};
    shifts_commit_t c = sfx_commit(3, 2, 0);
    prepared();
    c.reserved[6] = 1;
    CHECK_EQ_U64(t, commit_it(&c), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, commit(3, 13), SHIFTS_REJECT_MALFORMED);
    CHECK_EQ_U64(t, stage(3, 0, 2, l, 1), 0);
    CHECK_EQ_U64(t, commit(3, 2), SHIFTS_REJECT_BAD_DEFAULTS);
    CHECK_EQ_U64(t, commit(3, 1), SHIFTS_REJECT_BAD_DEFAULTS);
    CHECK_EQ_U64(t, commit(4, 2), SHIFTS_REJECT_BAD_DEFAULTS);
    CHECK_EQ_U64(t, stage(3, 0, 2, l, 2), 0);
    CHECK_EQ_U64(t, commit(3, 2), SHIFTS_REJECT_BAD_DEFAULTS);
    l[1].count = 5;
    CHECK_EQ_U64(t, stage(4, 0, 2, l, 2), 0);
    CHECK_EQ_U64(t, commit(4, 2), SHIFTS_REJECT_NO_SERIES);
    CHECK(t, sfx_calendar_series(&g_w, 4, ""));
    CHECK_EQ_U64(t, commit(4, 2), 0);
    CHECK_EQ_U64(t, shifts_defaults(&g_w.staff, g_w.staff.staging.series)->n_heads, 12);
}

static void t_commit_of_a_staging_split_over_two_stages(ctest_t *t) {
    shifts_line_t l[12];
    unsigned i;
    prepared();
    for (i = 0; i < 12; i++) l[i] = sfx_line(i % 2 == 0 ? SFX_BARMAN : SFX_HOST, 1, (int16_t)(-10 * (int)i), 0);
    CHECK_EQ_U64(t, stage(3, 0, 12, l, 8), 0);
    CHECK_EQ_U64(t, commit(3, 12), SHIFTS_REJECT_BAD_DEFAULTS);
    CHECK_EQ_U64(t, stage(3, 8, 12, l + 8, 4), 0);
    CHECK_EQ_U64(t, g_w.staff.staging.have, 0x0FFF);
    CHECK_EQ_U64(t, commit(3, 12), 0);
    CHECK_EQ_U64(t, g_w.staff.series[0].n_lines, 12);
    CHECK_EQ_I64(t, g_w.staff.series[0].line[11].start_offset, -110);
    CHECK_EQ_U64(t, stage(3, 0, 12, l, 1), 0);
    CHECK_EQ_U64(t, g_w.staff.staging.have, 0x0001);
    CHECK_EQ_U64(t, commit(3, 12), SHIFTS_REJECT_BAD_DEFAULTS);
}

static void t_a_command_that_does_not_decode_yields_nothing(ctest_t *t) {
    shifts_position_t p = sfx_position(0, "barman", 1);
    ev_t cmd = sfx_ev(SHIFTS_PUT_POSITION, &p, sizeof p);
    const void *slices[3] = {&g_w.staff, &g_w.cal, &g_w.people};
    const void *partial[3] = {&g_w.staff, NULL, &g_w.people};
    rx_emit_t emit = {g_out, 0, 2};
    sfx_reset(&g_w);
    cmd.h.ver = 2;
    shifts_react(slices, &cmd, &emit);
    CHECK_EQ_U64(t, emit.n, 0);
    cmd = sfx_ev(SHIFTS_POSITION_SET, &p, sizeof p);
    shifts_react(slices, &cmd, &emit);
    CHECK_EQ_U64(t, emit.n, 0);
    cmd = sfx_ev(SHIFTS_PUT_POSITION, &p, sizeof p);
    shifts_react(partial, &cmd, &emit);
    shifts_react(NULL, &cmd, &emit);
    shifts_react(slices, NULL, &emit);
    shifts_react(slices, &cmd, NULL);
    CHECK_EQ_U64(t, emit.n, 0);
    shifts_react(slices, &cmd, &emit);
    CHECK_EQ_U64(t, emit.n, 1);
}

CTEST_SUITE("shifts_react_defaults",
    {"put_position_adds_at_the_lowest_free_id", t_put_position_adds_at_the_lowest_free_id},
    {"put_position_changes_a_set_id_and_is_silent_when_identical",
     t_put_position_changes_a_set_id_and_is_silent_when_identical},
    {"put_position_rejects_in_check_order", t_put_position_rejects_in_check_order},
    {"a_position_name_follows_the_text_rules", t_a_position_name_follows_the_text_rules},
    {"stage_defaults_emits_once_and_then_nothing", t_stage_defaults_emits_once_and_then_nothing},
    {"stage_defaults_rejects_a_malformed_shape", t_stage_defaults_rejects_a_malformed_shape},
    {"stage_defaults_rejects_lines_in_check_order", t_stage_defaults_rejects_lines_in_check_order},
    {"commit_defaults_sets_and_then_changes_nothing", t_commit_defaults_sets_and_then_changes_nothing},
    {"commit_defaults_rejects_in_check_order", t_commit_defaults_rejects_in_check_order},
    {"commit_of_a_staging_split_over_two_stages", t_commit_of_a_staging_split_over_two_stages},
    {"a_command_that_does_not_decode_yields_nothing", t_a_command_that_does_not_decode_yields_nothing})
