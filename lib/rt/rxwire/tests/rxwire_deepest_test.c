#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rxwire/rxwire.h"

enum { MOST_REACTORS = 255, CHAIN_TYPES = MOST_REACTORS + 1, FIRST_CHAIN_ROW = RXW_MAX_TYPES - CHAIN_TYPES };

static ev_type_t g_types[RXW_MAX_TYPES];
static uint16_t g_ids[RXW_MAX_TYPES];
static rx_reactor_desc_t g_reactors[MOST_REACTORS];
static rx_fold_desc_t g_fold;
static rx_wiring_t g_wiring;

static void trap_fold(void *slice, const ev_t *event) {
    (void)slice;
    (void)event;
    abort();
}

static void trap_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    (void)slices;
    (void)event;
    (void)out;
    abort();
}

static uint16_t id_of_row(unsigned row) {
    return (uint16_t)(2u * row + 5u);
}

static void fill_types(void) {
    unsigned row;
    for (row = 0; row < RXW_MAX_TYPES; row++) {
        g_ids[row] = id_of_row(row);
        g_types[row] = (ev_type_t){g_ids[row], 1, EV_EPHEMERAL, 0, 0, "deep.type"};
    }
}

static void chain_reactors(unsigned reactors, bool ranked_up) {
    unsigned link;
    memset(g_reactors, 0, sizeof g_reactors);
    for (link = 0; link < reactors; link++) {
        rx_reactor_desc_t *reactor = &g_reactors[link];
        reactor->in = &g_ids[FIRST_CHAIN_ROW + link];
        reactor->n_in = 1;
        reactor->emits = &g_ids[FIRST_CHAIN_ROW + link + 1u];
        reactor->n_emits = 1;
        reactor->max_emit = 1;
        reactor->rank = (uint8_t)(ranked_up ? link : MOST_REACTORS - 1u - link);
        reactor->fn = trap_react;
        reactor->name = "deep.react";
    }
}

static void build_chain(unsigned reactors, bool ranked_up) {
    fill_types();
    chain_reactors(reactors, ranked_up);
    g_fold = (rx_fold_desc_t){0, &g_ids[FIRST_CHAIN_ROW + reactors], 1, trap_fold, "deep.fold"};
    g_wiring = (rx_wiring_t){g_types, RXW_MAX_TYPES, &g_fold, 1, g_reactors, (uint8_t)reactors, 1};
}

static void t_the_longest_possible_chain_reports_its_full_depth_of_256(ctest_t *t) {
    rxwire_report_t report;
    build_chain(MOST_REACTORS, true);
    CHECK_EQ_I64(t, (int64_t)rxwire_validate(&g_wiring, &report), (int64_t)RXW_QUEUE_BOUND);
    CHECK_EQ_U64(t, report.depth, CHAIN_TYPES);
    CHECK_EQ_U64(t, report.type, id_of_row(FIRST_CHAIN_ROW));
    CHECK_EQ_U64(t, report.fanout, RXW_NONE);
}

static void t_a_chain_one_shorter_reports_255(ctest_t *t) {
    rxwire_report_t report;
    build_chain(MOST_REACTORS - 1u, true);
    CHECK_EQ_I64(t, (int64_t)rxwire_validate(&g_wiring, &report), (int64_t)RXW_QUEUE_BOUND);
    CHECK_EQ_U64(t, report.depth, CHAIN_TYPES - 1u);
    CHECK_EQ_U64(t, report.type, id_of_row(FIRST_CHAIN_ROW));
}

static void t_a_chain_of_32_types_at_the_end_of_a_full_table_is_valid(ctest_t *t) {
    rxwire_report_t report;
    build_chain(RX_QUEUE_CAP - 1u, true);
    CHECK_EQ_I64(t, (int64_t)rxwire_validate(&g_wiring, &report), (int64_t)RXW_OK);
    CHECK_EQ_U64(t, report.depth, RX_QUEUE_CAP);
    CHECK_EQ_U64(t, report.fanout, 1);
}

static void t_falling_ranks_on_the_longest_chain_are_a_rank_cycle_not_a_depth(ctest_t *t) {
    rxwire_report_t report;
    build_chain(MOST_REACTORS, false);
    CHECK_EQ_I64(t, (int64_t)rxwire_validate(&g_wiring, &report), (int64_t)RXW_RANK_CYCLE);
    CHECK_EQ_U64(t, report.depth, 0);
}

CTEST_SUITE("rxwire_deepest",
    {"the_longest_possible_chain_reports_its_full_depth_of_256",
     t_the_longest_possible_chain_reports_its_full_depth_of_256},
    {"a_chain_one_shorter_reports_255", t_a_chain_one_shorter_reports_255},
    {"a_chain_of_32_types_at_the_end_of_a_full_table_is_valid",
     t_a_chain_of_32_types_at_the_end_of_a_full_table_is_valid},
    {"falling_ranks_on_the_longest_chain_are_a_rank_cycle_not_a_depth",
     t_falling_ranks_on_the_longest_chain_are_a_rank_cycle_not_a_depth})
