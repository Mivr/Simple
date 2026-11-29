#include "ctest/ctest.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"

static app_t g_app;
static app_replay_t g_replayed;

static void t_more_adapters_than_the_root_holds_are_refused(ctest_t *t) {
    fxn_reset();
    CHECK(t, fx_start());
    CHECK_EQ_I64(t, app_open(&g_app, fx_fs(), NULL, 0, &g_replayed), APP_E_ADAPTERS);
    CHECK_EQ_STR(t, app_rc_text(APP_E_ADAPTERS), "the adapters do not fit together");
}

CTEST_SUITE("app_too_many_adapters",
            {"more_adapters_than_the_root_holds_are_refused", t_more_adapters_than_the_root_holds_are_refused})
