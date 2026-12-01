#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/base/hub/tests/hubfx.h"

enum { INDEX_ENTRIES_AT_LIMIT = (HUB_INDEX_BYTES - 16 - 10 * 6) / 2 };

static hub_t g_hub;
static _Alignas(64) unsigned char g_big[HUB_SLICE_MAX_BYTES];

static bool opens(size_t n) {
    hub_report_t r;
    return hgen_open(&g_hub, n, &r) == HUB_OK && r.rc == HUB_OK && r.module == HUB_NO_MODULE;
}

static bool too_many(size_t n, uint16_t module) {
    hub_report_t r;
    return hgen_open(&g_hub, n, &r) == HUB_E_TOO_MANY && r.rc == HUB_E_TOO_MANY && r.module == module &&
           r.wiring.err == RXW_OK && hub_type(&g_hub, CLUB_TICK) == NULL;
}

static void t_modules_open_at_the_limit_and_one_more_is_an_argument_error(ctest_t *t) {
    hub_report_t r;
    hgen_reset();
    CHECK(t, opens(HUB_MAX_MODULES));
    CHECK_EQ_U64(t, hgen_open(&g_hub, HUB_MAX_MODULES + 1, &r), HUB_E_ARG);
    CHECK_EQ_U64(t, r.module, HUB_NO_MODULE);
    CHECK_EQ_U64(t, hub_memory_bytes(hgen_modules(), HUB_MAX_MODULES + 1), 0);
}

static void t_types_open_at_the_limit_with_the_root_rows_and_one_more_is_refused(ctest_t *t) {
    size_t own = HUB_MAX_TYPES - club_root_n_types;
    hgen_reset();
    hgen_types(hgen_module(0), 200, HGEN_FIRST_ID, EV_EPHEMERAL);
    hgen_types(hgen_module(1), own - 200, HGEN_FIRST_ID + 200, EV_EPHEMERAL);
    CHECK(t, opens(2));
    CHECK(t, hub_type(&g_hub, (uint16_t)(HGEN_FIRST_ID + own - 1)) != NULL);
    hgen_reset();
    hgen_types(hgen_module(0), 200, HGEN_FIRST_ID, EV_EPHEMERAL);
    hgen_types(hgen_module(1), own - 199, HGEN_FIRST_ID + 200, EV_EPHEMERAL);
    CHECK(t, too_many(2, 1));
}

static void t_folds_open_at_the_limit_and_one_more_is_refused(ctest_t *t) {
    hgen_reset();
    hgen_folds(hgen_module(0), 30, 0);
    hgen_folds(hgen_module(1), HUB_MAX_FOLDS - 30, 30);
    CHECK(t, opens(2));
    CHECK(t, hub_slice(&g_hub, HUB_MAX_FOLDS - 1) != NULL);
    hgen_reset();
    hgen_folds(hgen_module(0), 30, 0);
    hgen_folds(hgen_module(1), HUB_MAX_FOLDS - 29, 30);
    CHECK(t, too_many(2, 1));
}

static void t_reactors_open_at_the_limit_and_one_more_is_refused(ctest_t *t) {
    hgen_reset();
    hgen_reactors(hgen_module(0), 30);
    hgen_reactors(hgen_module(1), HUB_MAX_REACTORS - 30);
    CHECK(t, opens(2));
    hgen_reset();
    hgen_reactors(hgen_module(0), 30);
    hgen_reactors(hgen_module(1), HUB_MAX_REACTORS - 29);
    CHECK(t, too_many(2, 1));
}

static void one_reactor_reading(size_t reads) {
    club_reactor_t *r;
    hgen_reset();
    hgen_folds(hgen_module(0), 1, 0);
    r = hgen_reactors(hgen_module(1), 1);
    r->reads = hgen_same_slices(0);
    r->n_reads = (uint8_t)reads;
}

static void t_one_reactor_reads_up_to_16_slices_and_17_is_refused(ctest_t *t) {
    one_reactor_reading(RX_MAX_READS);
    CHECK(t, opens(2));
    one_reactor_reading(RX_MAX_READS + 1);
    CHECK(t, too_many(2, 1));
}

static void reactors_reading(size_t last_reads) {
    club_reactor_t *r;
    size_t i;
    const uint8_t *reads;
    hgen_reset();
    hgen_folds(hgen_module(0), 1, 0);
    reads = hgen_same_slices(0);
    r = hgen_reactors(hgen_module(0), 19);
    for (i = 0; i < 19; i++) {
        r[i].reads = reads;
        r[i].n_reads = RX_MAX_READS;
    }
    r = hgen_reactors(hgen_module(1), 2);
    r[0].reads = reads;
    r[0].n_reads = RX_MAX_READS;
    r[1].reads = reads;
    r[1].n_reads = (uint8_t)last_reads;
}

static void t_reads_in_total_open_at_the_limit_and_one_more_is_refused(ctest_t *t) {
    reactors_reading(0);
    CHECK(t, opens(2));
    reactors_reading(1);
    CHECK(t, too_many(2, 1));
}

static void one_reactor_emitting(size_t outputs) {
    club_reactor_t *r;
    hgen_reset();
    hgen_types(hgen_module(0), HUB_MAX_OUTPUTS + 2, HGEN_FIRST_ID, EV_EPHEMERAL);
    r = hgen_reactors(hgen_module(1), 2);
    r[0].in = hgen_same_ids(HGEN_FIRST_ID);
    r[0].n_in = 1;
    r[0].emits = hgen_run_of_ids(HGEN_FIRST_ID + 1);
    r[0].n_emits = HUB_MAX_OUTPUTS;
    r[0].max_emit = 1;
    r[1].in = r[0].in;
    r[1].n_in = 1;
    r[1].emits = r[0].emits;
    r[1].n_emits = (uint8_t)outputs;
    r[1].max_emit = 1;
}

static void t_outputs_open_at_16_distinct_types_and_17_are_refused(ctest_t *t) {
    one_reactor_emitting(HUB_MAX_OUTPUTS);
    CHECK(t, opens(2));
    one_reactor_emitting(HUB_MAX_OUTPUTS + 1);
    CHECK(t, too_many(2, 1));
}

static void folds_with_in_entries(size_t entries) {
    club_fold_t *f;
    size_t i;
    hgen_reset();
    hgen_types(hgen_module(0), 1, HGEN_FIRST_ID, EV_DURABLE);
    f = hgen_folds(hgen_module(0), 16, 0);
    for (i = 0; i < 16; i++) {
        size_t here = entries > HGEN_LIST ? HGEN_LIST : entries;
        f[i].in = hgen_same_ids(HGEN_FIRST_ID);
        f[i].n_in = (uint8_t)here;
        entries -= here;
    }
}

static void t_index_bytes_open_at_the_limit_and_eight_more_are_refused(ctest_t *t) {
    folds_with_in_entries(INDEX_ENTRIES_AT_LIMIT);
    CHECK(t, opens(1));
    folds_with_in_entries(INDEX_ENTRIES_AT_LIMIT + 1);
    CHECK(t, too_many(1, HUB_NO_MODULE));
}

static void t_a_slice_opens_at_the_byte_limit_and_one_byte_more_is_refused(ctest_t *t) {
    club_fold_t *f;
    hub_report_t r;
    hgen_reset();
    f = hgen_folds(hgen_module(1), 1, 0);
    f->bytes = HUB_SLICE_MAX_BYTES;
    memset(g_big, 0xA5, sizeof g_big);
    CHECK_EQ_U64(t, hub_memory_bytes(hgen_modules(), 2), HUB_SLICE_MAX_BYTES);
    CHECK_EQ_U64(t, hub_open(&g_hub, hgen_modules(), 2, g_big, sizeof g_big, &r), HUB_OK);
    CHECK_EQ_U64(t, hub_slice_bytes(&g_hub, 0), HUB_SLICE_MAX_BYTES);
    CHECK_EQ_U64(t, g_big[HUB_SLICE_MAX_BYTES - 1], 0);
    f->bytes = HUB_SLICE_MAX_BYTES + 1;
    CHECK_EQ_U64(t, hub_open(&g_hub, hgen_modules(), 2, g_big, sizeof g_big, &r), HUB_E_SLICE_BYTES);
    CHECK_EQ_U64(t, r.module, 1);
    CHECK_EQ_U64(t, hub_memory_bytes(hgen_modules(), 2), 0);
}

static void t_the_type_limit_is_checked_before_the_fold_limit(ctest_t *t) {
    hgen_reset();
    hgen_folds(hgen_module(0), HUB_MAX_FOLDS + 1, 0);
    hgen_types(hgen_module(1), HUB_MAX_TYPES, HGEN_FIRST_ID, EV_EPHEMERAL);
    CHECK(t, too_many(2, 1));
}

enum { PINNED_TYPES = 320, PINNED_MODULES = 32, TYPES_PER_MODULE = 10 };

static void spread_types(size_t modules, size_t own) {
    size_t module, placed = 0;
    hgen_reset();
    for (module = 0; module < modules; module++) {
        size_t here = module + 1 == modules ? own - placed : TYPES_PER_MODULE;
        hgen_types(hgen_module(module), here, (uint16_t)(HGEN_FIRST_ID + placed), EV_EPHEMERAL);
        placed += here;
    }
}

static void t_the_hub_holds_320_types_and_32_modules(ctest_t *t) {
    CHECK_EQ_U64(t, HUB_MAX_TYPES, PINNED_TYPES);
    CHECK_EQ_U64(t, RXW_MAX_TYPES, PINNED_TYPES);
    CHECK_EQ_U64(t, HUB_MAX_MODULES, PINNED_MODULES);
}

static void t_32_modules_sharing_320_types_open(ctest_t *t) {
    size_t own = PINNED_TYPES - club_root_n_types;
    spread_types(PINNED_MODULES, own);
    CHECK(t, opens(PINNED_MODULES));
    CHECK(t, hub_type(&g_hub, HGEN_FIRST_ID) != NULL);
    CHECK(t, hub_type(&g_hub, (uint16_t)(HGEN_FIRST_ID + own - 1)) != NULL);
    CHECK(t, hub_type(&g_hub, (uint16_t)(HGEN_FIRST_ID + own)) == NULL);
}

static void t_the_321st_type_is_refused_at_the_32nd_module(ctest_t *t) {
    spread_types(PINNED_MODULES, PINNED_TYPES - club_root_n_types + 1);
    CHECK(t, too_many(PINNED_MODULES, PINNED_MODULES - 1));
}

static void t_a_33rd_module_is_an_argument_error_even_without_types(ctest_t *t) {
    hub_report_t report;
    spread_types(PINNED_MODULES, PINNED_TYPES - club_root_n_types);
    CHECK_EQ_U64(t, hgen_open(&g_hub, PINNED_MODULES + 1, &report), HUB_E_ARG);
    CHECK_EQ_U64(t, report.rc, HUB_E_ARG);
    CHECK_EQ_U64(t, report.module, HUB_NO_MODULE);
    CHECK(t, hub_type(&g_hub, HGEN_FIRST_ID) == NULL);
    CHECK_EQ_U64(t, hub_memory_bytes(hgen_modules(), PINNED_MODULES + 1), 0);
}

CTEST_SUITE("hub_limits",
    {"modules_open_at_the_limit_and_one_more_is_an_argument_error",
     t_modules_open_at_the_limit_and_one_more_is_an_argument_error},
    {"types_at_the_limit_with_the_root_rows_and_one_more_is_refused",
     t_types_open_at_the_limit_with_the_root_rows_and_one_more_is_refused},
    {"folds_open_at_the_limit_and_one_more_is_refused", t_folds_open_at_the_limit_and_one_more_is_refused},
    {"reactors_open_at_the_limit_and_one_more_is_refused", t_reactors_open_at_the_limit_and_one_more_is_refused},
    {"one_reactor_reads_up_to_16_slices_and_17_is_refused", t_one_reactor_reads_up_to_16_slices_and_17_is_refused},
    {"reads_in_total_open_at_the_limit_and_one_more_is_refused",
     t_reads_in_total_open_at_the_limit_and_one_more_is_refused},
    {"outputs_open_at_16_distinct_types_and_17_are_refused", t_outputs_open_at_16_distinct_types_and_17_are_refused},
    {"index_bytes_open_at_the_limit_and_eight_more_are_refused",
     t_index_bytes_open_at_the_limit_and_eight_more_are_refused},
    {"a_slice_opens_at_the_byte_limit_and_one_byte_more_is_refused",
     t_a_slice_opens_at_the_byte_limit_and_one_byte_more_is_refused},
    {"the_type_limit_is_checked_before_the_fold_limit", t_the_type_limit_is_checked_before_the_fold_limit},
    {"the_hub_holds_320_types_and_32_modules", t_the_hub_holds_320_types_and_32_modules},
    {"32_modules_sharing_320_types_open", t_32_modules_sharing_320_types_open},
    {"the_321st_type_is_refused_at_the_32nd_module", t_the_321st_type_is_refused_at_the_32nd_module},
    {"a_33rd_module_is_an_argument_error_even_without_types",
     t_a_33rd_module_is_an_argument_error_even_without_types})
