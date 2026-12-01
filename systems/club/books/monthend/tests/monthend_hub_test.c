#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/books/monthend/tests/mefx.h"

enum { HUB_MEMORY = 1048576, FACTS_CAP = 32, MODULES = 1, NO_RUN = 1000 };

static hub_t g_live, g_replay;
static _Alignas(64) unsigned char g_live_memory[HUB_MEMORY];
static _Alignas(64) unsigned char g_replay_memory[HUB_MEMORY];
static ev_t g_facts[FACTS_CAP];
static hub_memlog_t g_log;
static const club_module_t *const g_modules[MODULES] = {&monthend_module};

static hub_rc_t open_hub(hub_t *hub, unsigned char *memory) {
    hub_report_t report;
    return hub_open(hub, g_modules, MODULES, memory, HUB_MEMORY, &report);
}

static bool start(void) {
    memset(&g_log, 0, sizeof g_log);
    g_log.facts = g_facts;
    g_log.facts_cap = FACTS_CAP;
    return open_hub(&g_live, g_live_memory) == HUB_OK;
}

static unsigned run(uint16_t type, const void *payload, size_t bytes) {
    ev_t command = mefx_ev(type, payload, bytes);
    hub_out_t out = hub_memlog_out(&g_log);
    hub_ran_t ran;
    if (hub_run(&g_live, &command, &out, &ran) != HUB_OK) return NO_RUN;
    return ran.facts;
}

static const monthend_slice_t *slice(void) {
    return hub_slice(&g_live, MONTHEND_SLICE);
}

static bool month_closed_and_reopened(void) {
    int32_t october = mefx_month("2026-10");
    monthend_mark_t waiver = mefx_waiver(october, MONTHEND_ITEM_SHIFTS, 0, 0, "Door nights checked by hand");
    monthend_close_t closing = mefx_close(october);
    monthend_reopen_t reopen = mefx_reopen(october, "Shift times fixed");
    monthend_class_t entry = mefx_class(mefx_eik_short, MONTHEND_CLASS_UTILITIES);
    if (!start()) return false;
    return run(MONTHEND_MARK, &waiver, sizeof waiver) == 1 && run(MONTHEND_CLOSE, &closing, sizeof closing) == 1 &&
           run(MONTHEND_MARK, &waiver, sizeof waiver) == 1 && run(MONTHEND_REOPEN, &reopen, sizeof reopen) == 1 &&
           run(MONTHEND_PUT_CLASS, &entry, sizeof entry) == 1;
}

static void t_the_module_opens_alone_in_the_hub(ctest_t *test) {
    CHECK(test, hub_memory_bytes(g_modules, MODULES) <= HUB_MEMORY);
    CHECK_EQ_U64(test, open_hub(&g_live, g_live_memory), HUB_OK);
    CHECK_EQ_U64(test, hub_slice_bytes(&g_live, MONTHEND_SLICE), sizeof(monthend_slice_t));
    CHECK(test, hub_type(&g_live, MONTHEND_REJECTED) != NULL);
    CHECK(test, hub_type(&g_live, MONTHEND_PUT_CLASS) != NULL);
}

static void t_commands_through_the_hub_give_one_fact_each(ctest_t *test) {
    int32_t october = mefx_month("2026-10");
    CHECK(test, month_closed_and_reopened());
    CHECK_EQ_U64(test, g_log.n_facts, 5);
    CHECK_EQ_U64(test, g_facts[0].h.type, MONTHEND_MARKED);
    CHECK_EQ_U64(test, g_facts[1].h.type, MONTHEND_CLOSED);
    CHECK_EQ_U64(test, g_facts[2].h.type, MONTHEND_REJECTED);
    CHECK_EQ_U64(test, g_facts[3].h.type, MONTHEND_REOPENED);
    CHECK_EQ_U64(test, g_facts[4].h.type, MONTHEND_CLASS_SET);
    CHECK(test, !monthend_month_closed(slice(), october));
    CHECK_EQ_U64(test, monthend_month(slice(), october)->reopens, 1);
    CHECK(test, monthend_mark(slice(), october, MONTHEND_ITEM_SHIFTS, 0, 0) != NULL);
    CHECK_EQ_U64(test, monthend_class(slice(), core_str_from_cstr(mefx_eik_short)), MONTHEND_CLASS_UTILITIES);
    CHECK_EQ_U64(test, slice()->n_rejected, 1);
}

static void t_replaying_the_logged_facts_rebuilds_the_slice(ctest_t *test) {
    CHECK(test, month_closed_and_reopened());
    CHECK_EQ_U64(test, open_hub(&g_replay, g_replay_memory), HUB_OK);
    CHECK_EQ_U64(test, hub_memlog_replay(&g_replay, &g_log), HUB_OK);
    CHECK_EQ_MEM(test, hub_slice(&g_replay, MONTHEND_SLICE), sizeof(monthend_slice_t), slice(),
                 sizeof(monthend_slice_t));
}

CTEST_SUITE("monthend_hub",
    {"the_module_opens_alone_in_the_hub", t_the_module_opens_alone_in_the_hub},
    {"commands_through_the_hub_give_one_fact_each", t_commands_through_the_hub_give_one_fact_each},
    {"replaying_the_logged_facts_rebuilds_the_slice", t_replaying_the_logged_facts_rebuilds_the_slice})
