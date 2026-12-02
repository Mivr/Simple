#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evcat/runtime_lock.h"
#include "lib/rt/evdecl/evdecl.h"

static void t_runtime_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&ev_rt_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_runtime_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&ev_rt_catalog, runtime_lock, runtime_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_runtime_kinds_find_their_entries(ctest_t *test) {
    CHECK(test, evcat_entry(&ev_rt_catalog, EV_KIND_STEP_REFUSED) == &ev_rt_step_refused_entry);
    CHECK(test, evcat_entry(&ev_rt_catalog, EV_KIND_STARTED) == &ev_rt_started_entry);
    CHECK(test, evcat_entry(&ev_rt_catalog, 2) == NULL);
}

CTEST_SUITE("evcat_runtime_lock",
            {"runtime_catalog_layout_holds", t_runtime_catalog_layout_holds},
            {"runtime_lock_matches_catalog", t_runtime_lock_matches_catalog},
            {"runtime_kinds_find_their_entries", t_runtime_kinds_find_their_entries})
