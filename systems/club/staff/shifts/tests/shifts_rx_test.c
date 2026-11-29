#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/elog/elog.h"
#include "lib/rt/rx/rx.h"
#include "lib/rt/rxindex/rxindex.h"
#include "systems/club/staff/shifts/tests/sfx.h"

enum { QUEUE_CAP = 64, LOG_CAP = 1024, INDEX_WORDS = 8192, FAILED = 1000 };

typedef struct {
    rx_t rx;
    cal_slice_t cal;
    people_slice_t people;
    shifts_slice_t staff;
    uint8_t spare[SFX_SLICES];
    rx_slice_t slices[SFX_SLICES];
    ev_t queue[QUEUE_CAP];
    ev_t log[LOG_CAP];
    uint64_t index[INDEX_WORDS];
} runtime_t;

static runtime_t g_live, g_again;
static rx_wiring_t g_wiring;
static rx_effects_t g_fx;

static void lay_out_slices(runtime_t *r) {
    unsigned i;
    for (i = 0; i < SFX_SLICES; i++) r->slices[i] = (rx_slice_t){&r->spare[i], 1};
    r->slices[CLUB_SLICE_CALENDAR] = (rx_slice_t){&r->cal, sizeof r->cal};
    r->slices[CLUB_SLICE_PEOPLE] = (rx_slice_t){&r->people, sizeof r->people};
    r->slices[SHIFTS_SLICE] = (rx_slice_t){&r->staff, sizeof r->staff};
}

static bool start(runtime_t *r) {
    rx_config_t cfg;
    memset(r, 0, sizeof *r);
    lay_out_slices(r);
    g_wiring = sfx_wiring();
    if (rxwire_index_bytes(&g_wiring) > sizeof r->index) return false;
    cfg = (rx_config_t){
        .wiring = &g_wiring,
        .slices = r->slices,
        .n_slices = SFX_SLICES,
        .queue = r->queue,
        .qcap = QUEUE_CAP,
        .log_storage = r->log,
        .log_cap = LOG_CAP,
        .index_storage = r->index,
        .index_cap = sizeof r->index,
        .scratch = NULL,
        .scratch_cap = 0,
        .versions = RX_VERSIONS_BY_CALL,
    };
    return rx_init(&r->rx, &cfg);
}

static unsigned run_event(const ev_t *e) {
    if (!rx_push(&g_live.rx, e) || !rx_step(&g_live.rx, &g_fx) || g_fx.flags != 0) return FAILED;
    return g_fx.n;
}

static unsigned run(uint16_t type, const void *payload, size_t n) {
    ev_t e = sfx_ev(type, payload, n);
    return run_event(&e);
}

static unsigned tick(int64_t now_utc) {
    club_tick_t t = {now_utc, 5};
    return run(CLUB_TICK, &t, sizeof t);
}

static unsigned add_person(void) {
    ev_t e;
    if (!people_make_add(&e, core_str_from_cstr("alex@example.test"), core_str_from_cstr("Alex Example")))
        return FAILED;
    return run_event(&e);
}

static unsigned fill_calendar(void) {
    cal_brand_t b;
    cal_series_t s;
    cal_event_core_t c;
    cal_event_series_t link;
    memset(&b, 0, sizeof b);
    memset(&s, 0, sizeof s);
    memset(&c, 0, sizeof c);
    b.brand = 1;
    sfx_series_id(s.id, 3);
    memcpy(s.name, "Velvet Nights", 13);
    sfx_event_id(c.id, 1);
    c.start_utc = sfx_start(1);
    c.end_utc = sfx_start(1) + 6 * SFX_HOUR;
    c.brand = 1;
    c.status = 1;
    sfx_event_id(link.id, 1);
    sfx_series_id(link.series, 3);
    return run(CAL_PUT_BRAND, &b, sizeof b) + run(CAL_PUT_SERIES, &s, sizeof s) + run(CAL_PUT_EVENT, &c, sizeof c) +
           run(CAL_PUT_EVENT_SERIES, &link, sizeof link);
}

static unsigned set_defaults(void) {
    shifts_line_t l[2] = {sfx_line(SFX_BARMAN, 2, -60, 60), sfx_line(SFX_HOST, 1, -30, 0)};
    shifts_position_t barman = sfx_position(0, "barman", 7000), host = sfx_position(0, "host", 6500);
    shifts_stage_t st = sfx_stage(3, 0, 2, l, 2);
    shifts_commit_t c = sfx_commit(3, 2, SFX_T0);
    return run(SHIFTS_PUT_POSITION, &barman, sizeof barman) + run(SHIFTS_PUT_POSITION, &host, sizeof host) +
           run(SHIFTS_STAGE_DEFAULTS, &st, sizeof st) + run(SHIFTS_COMMIT_DEFAULTS, &c, sizeof c);
}

static unsigned assign_with_note(void) {
    shifts_put_t p = sfx_put(1, SFX_BARMAN, 1, 1);
    shifts_note_t n = sfx_note(1, SFX_HOST, 1, "brings the guest list");
    return run(SHIFTS_ASSIGN, &p, sizeof p) + run(SHIFTS_PUT_NOTE, &n, sizeof n);
}

static void t_a_tool_like_sequence_and_ticks_run_through_rx(ctest_t *t) {
    const shifts_entry_t *e;
    CHECK(t, start(&g_live));
    CHECK_EQ_U64(t, add_person(), 2);
    CHECK_EQ_U64(t, fill_calendar(), 4);
    CHECK_EQ_U64(t, set_defaults(), 4);
    CHECK_EQ_U64(t, assign_with_note(), 3);
    CHECK_EQ_U64(t, g_fx.ev[1].h.type, SHIFTS_NOTE_SET);
    CHECK_EQ_U64(t, tick(sfx_start(1) - 60), 0);
    CHECK_EQ_U64(t, tick(sfx_start(1) + 60), 1);
    CHECK_EQ_U64(t, g_fx.ev[0].h.type, SHIFTS_EVENT_FROZEN);
    CHECK_EQ_U64(t, g_fx.ev[0].h.seq, elog_len(rx_log(&g_live.rx)));
    CHECK_EQ_U64(t, tick(sfx_start(1) + 61), 0);
    e = sfx_entry(&g_live.staff, 1);
    CHECK(t, e != NULL && e->state == SHIFTS_ENTRY_FROZEN && e->n_rows == 3);
    CHECK_EQ_U64(t, e->row[0].person, 1);
    CHECK(t, rx_version(&g_live.rx, SHIFTS_SLICE) > 0);
}

static unsigned replay_into(runtime_t *r) {
    elog_it_t it;
    const ev_t *e;
    unsigned n = 0;
    if (!start(r) || !elog_since(rx_log(&g_live.rx), elog_oldest(rx_log(&g_live.rx)), &it)) return 0;
    while ((e = elog_next(&it)) != NULL) {
        if (!rx_push(&r->rx, e) || !rx_step(&r->rx, &g_fx) || g_fx.n != 0) return 0;
        n++;
    }
    return n;
}

static void t_replaying_the_log_rebuilds_all_three_slices(ctest_t *t) {
    CHECK(t, start(&g_live));
    CHECK_EQ_U64(t, add_person() + fill_calendar() + set_defaults() + assign_with_note(), 13);
    CHECK_EQ_U64(t, tick(sfx_start(1) + 60), 1);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 14);
    CHECK_EQ_U64(t, replay_into(&g_again), 14);
    CHECK_EQ_MEM(t, &g_again.cal, sizeof g_again.cal, &g_live.cal, sizeof g_live.cal);
    CHECK_EQ_MEM(t, &g_again.people, sizeof g_again.people, &g_live.people, sizeof g_live.people);
    CHECK_EQ_MEM(t, &g_again.staff, sizeof g_again.staff, &g_live.staff, sizeof g_live.staff);
}

CTEST_SUITE("shifts_rx",
    {"a_tool_like_sequence_and_ticks_run_through_rx", t_a_tool_like_sequence_and_ticks_run_through_rx},
    {"replaying_the_log_rebuilds_all_three_slices", t_replaying_the_log_rebuilds_all_three_slices})
