#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/appfx.h"

void fxr_reset(void);
void fxr_without_people(void);
void fxr_tally_in_the_root_range(void);
void fxr_spare_refuses_to_bind(void);
void fxr_spare_needs_too_much_context(void);
void fxr_spare_repeats_a_name(void);
void fxr_spare_has_a_bad_schema(void);
void fxr_spare_is_empty(void);

enum { TALLY_SLICE = 40, TALLY_ADDED = 0x0B40 };

static const char k_ana[] = "ana@example.com";

static app_t g_app;
static app_replay_t g_replayed;
static ev_t g_log[FX_LOG_MAX];

static app_rc_t open_app(void) {
    return fx_access_log(&g_app) ? app_open(&g_app, fx_fs(), NULL, 0, &g_replayed) : APP_E_CREDENTIALS;
}

static bool started(void) {
    fxr_reset();
    return fx_start();
}

static uint32_t tally_total(void) {
    const uint32_t *total = app_slice(&g_app, TALLY_SLICE, NULL);
    return total == NULL ? UINT32_MAX : *total;
}

static void t_a_module_the_hub_refuses_is_app_e_hub_with_its_name(ctest_t *t) {
    app_hub_refusal_t r;
    CHECK(t, started());
    fxr_tally_in_the_root_range();
    CHECK_EQ_I64(t, open_app(), APP_E_HUB);
    r = app_hub_refusal(&g_app);
    CHECK_EQ_I64(t, r.rc, HUB_E_ROOT);
    CHECK_EQ_STR(t, r.module, "tally");
    CHECK_EQ_I64(t, app_import(&g_app, NULL, 0, NULL), APP_E_ARG);
    fxr_reset();
    CHECK_EQ_I64(t, open_app(), APP_OK);
    CHECK_EQ_I64(t, app_hub_refusal(&g_app).rc, HUB_OK);
    CHECK_EQ_STR(t, app_hub_refusal(&g_app).module, "none");
}

static void t_a_toolset_that_refuses_to_bind_is_app_e_bind(ctest_t *t) {
    app_serve_t kind;
    CHECK(t, started());
    fxr_spare_refuses_to_bind();
    CHECK_EQ_I64(t, open_app(), APP_E_BIND);
    CHECK_EQ_U64(t, fx_status(fx_call(&g_app, fx_caller(k_ana), "show_tally", "{}", &kind)), 500);
    CHECK_EQ_I64(t, kind, APP_REFUSE);
}

static void t_a_toolset_context_that_does_not_fit_is_app_e_bind(ctest_t *t) {
    CHECK(t, started());
    fxr_spare_needs_too_much_context();
    CHECK_EQ_I64(t, open_app(), APP_E_BIND);
}

static void t_the_self_test_refuses_a_duplicate_tool_name(ctest_t *t) {
    CHECK(t, started());
    fxr_spare_repeats_a_name();
    CHECK_EQ_I64(t, open_app(), APP_E_TOOLS);
}

static void t_the_self_test_refuses_a_bad_schema(ctest_t *t) {
    CHECK(t, started());
    fxr_spare_has_a_bad_schema();
    CHECK_EQ_I64(t, open_app(), APP_E_TOOLS);
}

static void t_an_empty_toolset_keeps_its_row(ctest_t *t) {
    core_str_t r;
    CHECK(t, started());
    fxr_spare_is_empty();
    CHECK_EQ_I64(t, open_app(), APP_OK);
    r = fx_call_as(&g_app, k_ana, "show_tally", "{}");
    CHECK(t, fx_text_is(r, "Total 0."));
}

static void t_without_a_people_module_every_call_is_refused(ctest_t *t) {
    core_str_t r;
    CHECK(t, started());
    fxr_without_people();
    CHECK_EQ_I64(t, open_app(), APP_OK);
    r = fx_call_as(&g_app, k_ana, "show_tally", "{}");
    CHECK_EQ_U64(t, fx_status(r), 200);
    CHECK(t, fx_tool_error(r));
    CHECK(t, fx_text_is(r, "Refused: this server has no people list."));
    CHECK_EQ_U64(t, fx_file_size(app_log_name()), DLOG_HDR_BYTES);
}

static void t_two_commands_of_one_call_share_one_batch_and_one_corr(ctest_t *t) {
    uint64_t syncs;
    CHECK(t, started());
    CHECK_EQ_I64(t, open_app(), APP_OK);
    CHECK(t, fx_text_is(fx_call_as(&g_app, k_ana, "show_tally", "{}"), "Total 0."));
    syncs = fx_fsyncs();
    CHECK(t, fx_text_is(fx_call_as(&g_app, k_ana, "add_twice", "{}"), "Added twice."));
    CHECK_EQ_U64(t, fx_fsyncs(), syncs + 1u);
    CHECK_EQ_U64(t, fx_read_log(g_log, FX_LOG_MAX), 5);
    CHECK_EQ_U64(t, g_log[2].h.type, CLUB_CALLED);
    CHECK_EQ_U64(t, g_log[3].h.type, TALLY_ADDED);
    CHECK_EQ_U64(t, g_log[4].h.type, TALLY_ADDED);
    CHECK_EQ_U64(t, g_log[3].h.corr, 3);
    CHECK_EQ_U64(t, g_log[4].h.corr, 3);
    CHECK_EQ_U64(t, tally_total(), 7);
}

static void t_more_facts_than_one_batch_keep_one_called_and_one_corr(ctest_t *t) {
    size_t n;
    CHECK(t, started());
    CHECK_EQ_I64(t, open_app(), APP_OK);
    CHECK(t, fx_text_is(fx_call_as(&g_app, k_ana, "add_many", "{}"), "Added many."));
    n = fx_read_log(g_log, FX_LOG_MAX);
    CHECK_EQ_U64(t, n, 2u + 1u + 300u);
    CHECK_EQ_U64(t, g_log[2].h.type, CLUB_CALLED);
    for (size_t i = 3; i < n && i < FX_LOG_MAX; i++) {
        CHECK(t, g_log[i].h.type == TALLY_ADDED && g_log[i].h.corr == 3);
    }
    CHECK_EQ_U64(t, tally_total(), 300);
    CHECK_EQ_I64(t, open_app(), APP_OK);
    CHECK_EQ_U64(t, g_replayed.events, n);
    CHECK_EQ_U64(t, tally_total(), 300);
}

static void t_a_module_that_emits_more_than_it_declared_is_a_fault_not_a_stop(ctest_t *t) {
    app_serve_t kind;
    core_str_t r;
    CHECK(t, started());
    CHECK_EQ_I64(t, open_app(), APP_OK);
    CHECK(t, !app_take_fault(&g_app));
    r = fx_call(&g_app, fx_caller(k_ana), "greedy", "{}", &kind);
    CHECK_EQ_I64(t, kind, APP_ANSWER);
    CHECK(t, fx_text_is(r, "Failed: the module misbehaved."));
    CHECK(t, app_take_fault(&g_app));
    CHECK(t, !app_take_fault(&g_app));
    CHECK_EQ_U64(t, fx_read_log(g_log, FX_LOG_MAX), 4);
    CHECK_EQ_U64(t, g_log[3].h.type, TALLY_ADDED);
    CHECK_EQ_U64(t, tally_total(), 1);
    CHECK(t, fx_text_is(fx_call_as(&g_app, k_ana, "show_tally", "{}"), "Total 1."));
}

CTEST_SUITE("app_registry",
            {"a_module_the_hub_refuses_is_app_e_hub_with_its_name",
             t_a_module_the_hub_refuses_is_app_e_hub_with_its_name},
            {"a_toolset_that_refuses_to_bind_is_app_e_bind", t_a_toolset_that_refuses_to_bind_is_app_e_bind},
            {"a_toolset_context_that_does_not_fit_is_app_e_bind",
             t_a_toolset_context_that_does_not_fit_is_app_e_bind},
            {"the_self_test_refuses_a_duplicate_tool_name", t_the_self_test_refuses_a_duplicate_tool_name},
            {"the_self_test_refuses_a_bad_schema", t_the_self_test_refuses_a_bad_schema},
            {"an_empty_toolset_keeps_its_row", t_an_empty_toolset_keeps_its_row},
            {"without_a_people_module_every_call_is_refused", t_without_a_people_module_every_call_is_refused},
            {"two_commands_of_one_call_share_one_batch_and_one_corr",
             t_two_commands_of_one_call_share_one_batch_and_one_corr},
            {"more_facts_than_one_batch_keep_one_called_and_one_corr",
             t_more_facts_than_one_batch_keep_one_called_and_one_corr},
            {"a_module_that_emits_more_than_it_declared_is_a_fault_not_a_stop",
             t_a_module_that_emits_more_than_it_declared_is_a_fault_not_a_stop})
