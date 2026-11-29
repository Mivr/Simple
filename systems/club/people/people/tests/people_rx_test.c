#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/elog/elog.h"
#include "lib/rt/rx/rx.h"
#include "lib/rt/rxindex/rxindex.h"
#include "systems/club/people/people/people.h"

const ev_t *pfx_add(const char *name, const char *email);
const ev_t *pfx_rename(uint32_t person, const char *name);
const ev_t *pfx_remove(uint32_t person);
uint32_t pfx_person(people_slice_t *s, const char *name, const char *email);
unsigned pfx_run(people_slice_t *s, const ev_t *command);
people_rejected_t pfx_rejected(const ev_t *e);

enum { QUEUE_CAP = 64, LOG_CAP = 1024, INDEX_WORDS = 4096, LOCAL_SLICE = 0 };

static const uint8_t g_local_reads[] = {LOCAL_SLICE};
static rx_fold_desc_t g_folds[1];
static rx_reactor_desc_t g_reactors[1];
static rx_wiring_t g_w;
static people_slice_t g_people, g_replayed, g_expected, g_scratch;
static rx_slice_t g_slices[2];
static ev_t g_queue[QUEUE_CAP], g_queue2[QUEUE_CAP], g_log[LOG_CAP], g_log2[LOG_CAP];
static uint64_t g_index[INDEX_WORDS], g_index2[INDEX_WORDS];
static rx_t g_rx, g_rx2;
static rx_effects_t g_fx;

static bool slice_reads_are_people_only(const club_module_t *m) {
    const club_reactor_t *r = &m->reactors[0];
    return m->n_folds == 1 && m->n_reactors == 1 && m->folds[0].slice == CLUB_SLICE_PEOPLE && r->n_reads == 1 &&
           r->reads[0] == CLUB_SLICE_PEOPLE;
}

static bool wire_people_module(void) {
    const club_module_t *m = &people_module;
    const club_fold_t *f;
    const club_reactor_t *r;
    if (!slice_reads_are_people_only(m)) return false;
    f = &m->folds[0];
    r = &m->reactors[0];
    g_folds[0] = (rx_fold_desc_t){LOCAL_SLICE, f->in, f->n_in, f->fn, f->name};
    g_reactors[0] = (rx_reactor_desc_t){r->in,    r->n_in,     g_local_reads, 1,     r->emits,
                                        r->n_emits, r->max_emit, r->rank,       r->fn, r->name};
    g_w = (rx_wiring_t){m->types, m->n_types, g_folds, 1, g_reactors, 1, 1};
    return true;
}

static bool start_runtime(rx_t *rx, people_slice_t *s, rx_slice_t *slice, ev_t *queue, ev_t *log, uint64_t *index) {
    rx_config_t cfg;
    if (!wire_people_module()) return false;
    memset(s, 0, sizeof *s);
    *slice = (rx_slice_t){s, sizeof *s};
    if (rxwire_index_bytes(&g_w) > sizeof g_index) return false;
    cfg = (rx_config_t){&g_w, slice, 1, queue, QUEUE_CAP, log, LOG_CAP, index, sizeof g_index, &g_scratch,
                        sizeof g_scratch, RX_VERSIONS_BY_CONTENT};
    return rx_init(rx, &cfg);
}

static bool start(void) {
    return start_runtime(&g_rx, &g_people, &g_slices[0], g_queue, g_log, g_index);
}

static unsigned step(const ev_t *command, uint16_t *types, unsigned cap) {
    unsigned n = 0;
    if (!rx_push(&g_rx, command)) return 1000;
    while (rx_step(&g_rx, &g_fx)) {
        unsigned i;
        if (g_fx.flags != 0) return 1001;
        for (i = 0; i < g_fx.n && n < cap; i++) types[n++] = g_fx.ev[i].h.type;
    }
    return n;
}

static bool logged(uint64_t seq, uint16_t type) {
    elog_it_t it;
    const ev_t *e;
    if (!elog_since(rx_log(&g_rx), seq, &it)) return false;
    e = elog_next(&it);
    return e != NULL && e->h.type == type && e->h.seq == seq;
}

static void t_a_wiring_of_people_module_validates(ctest_t *t) {
    rxwire_report_t rep;
    CHECK(t, wire_people_module());
    CHECK_EQ_I64(t, rxwire_validate(&g_w, &rep), RXW_OK);
    CHECK_EQ_U64(t, rep.depth, 2);
    CHECK_EQ_U64(t, rep.fanout, PEOPLE_MAX_EMIT);
}

static void t_add_then_remove_leaves_the_expected_slice_and_logs_only_facts(ctest_t *t) {
    uint16_t types[8] = {0};
    CHECK(t, start());
    CHECK_EQ_U64(t, step(pfx_add("Ana Example", "ana@example.com"), types, 8), 2);
    CHECK_EQ_U64(t, types[0], PEOPLE_ADDED);
    CHECK_EQ_U64(t, types[1], PEOPLE_EMAIL_SET);
    CHECK_EQ_U64(t, step(pfx_remove(1), types, 8), 1);
    CHECK_EQ_U64(t, types[0], PEOPLE_REMOVED);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 3);
    CHECK(t, logged(1, PEOPLE_ADDED));
    CHECK(t, logged(2, PEOPLE_EMAIL_SET));
    CHECK(t, logged(3, PEOPLE_REMOVED));
    memset(&g_expected, 0, sizeof g_expected);
    CHECK_EQ_U64(t, pfx_person(&g_expected, "Ana Example", "ana@example.com"), 1);
    CHECK_EQ_U64(t, pfx_run(&g_expected, pfx_remove(1)), 1);
    CHECK_EQ_MEM(t, &g_people, sizeof g_people, &g_expected, sizeof g_expected);
}

static void t_a_refused_command_logs_one_rejection(ctest_t *t) {
    uint16_t types[8] = {0};
    CHECK(t, start());
    CHECK_EQ_U64(t, step(pfx_remove(5), types, 8), 1);
    CHECK_EQ_U64(t, types[0], PEOPLE_REJECTED);
    CHECK_EQ_U64(t, pfx_rejected(&g_fx.ev[0]).reason, PEOPLE_REJECT_NO_PERSON);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 1);
    CHECK_EQ_U64(t, g_people.n_rejected, 1);
}

static void t_an_unchanged_rename_logs_nothing(ctest_t *t) {
    uint16_t types[8] = {0};
    CHECK(t, start());
    CHECK_EQ_U64(t, step(pfx_add("Ana Example", ""), types, 8), 1);
    CHECK_EQ_U64(t, step(pfx_rename(1, "Ana Example"), types, 8), 0);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 1);
}

static unsigned replay_into_a_fresh_runtime(void) {
    elog_it_t it;
    const ev_t *e;
    unsigned n = 0;
    if (!start_runtime(&g_rx2, &g_replayed, &g_slices[1], g_queue2, g_log2, g_index2)) return 0;
    if (!elog_since(rx_log(&g_rx), elog_oldest(rx_log(&g_rx)), &it)) return 0;
    while ((e = elog_next(&it)) != NULL) {
        if (!rx_push(&g_rx2, e) || !rx_step(&g_rx2, &g_fx) || g_fx.n != 0) return 0;
        n++;
    }
    return n;
}

static void t_replaying_the_log_rebuilds_the_same_slice(ctest_t *t) {
    uint16_t types[8];
    CHECK(t, start());
    (void)step(pfx_add("Ana Example", "ana@example.com"), types, 8);
    (void)step(pfx_add("", "mira@example.com"), types, 8);
    (void)step(pfx_add("Ana Twin", "ANA@example.com"), types, 8);
    (void)step(pfx_rename(2, "Mira Example"), types, 8);
    (void)step(pfx_remove(1), types, 8);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 7);
    CHECK_EQ_U64(t, replay_into_a_fresh_runtime(), 7);
    CHECK_EQ_MEM(t, &g_replayed, sizeof g_replayed, &g_people, sizeof g_people);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx2)), 7);
}

CTEST_SUITE("people_rx",
    {"a_wiring_of_people_module_validates", t_a_wiring_of_people_module_validates},
    {"add_then_remove_leaves_the_expected_slice_and_logs_only_facts",
     t_add_then_remove_leaves_the_expected_slice_and_logs_only_facts},
    {"a_refused_command_logs_one_rejection", t_a_refused_command_logs_one_rejection},
    {"an_unchanged_rename_logs_nothing", t_an_unchanged_rename_logs_nothing},
    {"replaying_the_log_rebuilds_the_same_slice", t_replaying_the_log_rebuilds_the_same_slice})
