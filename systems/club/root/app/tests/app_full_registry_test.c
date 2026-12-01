#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/banktool/banktool.h"
#include "systems/club/bank/cardpay/cardpay.h"
#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/bank/wallet/wallet.h"
#include "systems/club/books/bankbook/bankbook.h"
#include "systems/club/books/booktool/booktool.h"
#include "systems/club/books/closetool/closetool.h"
#include "systems/club/books/fiscal/fiscal.h"
#include "systems/club/books/monthcheck/monthcheck.h"
#include "systems/club/books/monthend/monthend.h"
#include "systems/club/books/recon/recon.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/invoices/invoices/invoices.h"
#include "systems/club/invoices/invtool/invtool.h"
#include "systems/club/notify/alerts/alerts.h"
#include "systems/club/notify/alerttool/alerttool.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/src/registry.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"
#include "systems/club/staff/contracts/contracts.h"
#include "systems/club/staff/labourtool/labourtool.h"
#include "systems/club/viva/vivasync/vivasync.h"

enum {
    MODULES = 24,
    TOOLSETS = 15,
    TOOLS = 99,
    ADAPTERS = 4,
    WAVE3_MODULES_FROM = 12,
    WAVE3_TOOLSETS_FROM = 9,
    WAVE4_MODULES_FROM = 18,
    WAVE4_TOOLSETS_FROM = 12,
    MONTHEND_MODULES_FROM = 20,
    MONTHEND_TOOLSET_AT = 13,
    LABOUR_MODULE_AT = 23,
    LABOUR_TOOLSET_AT = 14,
    TICK_WEIGHT = 22,
    SYNC_NOW_WEIGHT = 10,
    TYPE_IDS = 65536,
    RANKS = 256,
    MINUTE_S = 60,
    HTTP_OK = 200,
    SECOND_MS = 1000
};

static const char k_ana[] = "ana@example.com";
static const char k_viva_keys[] = "VIVA_MERCHANT_ID=invented-merchant-7\n"
                                  "VIVA_API_KEY=invented-key-77\n"
                                  "VIVA_TILL_TERMINALS=16000009\n"
                                  "VIVA_SALES_FROM=2026-12-20\n";
static const char k_no_wallets[] = "[]";

static hub_t g_hub;
static hub_report_t g_report;
static _Alignas(64) unsigned char g_slices[APP_SLICE_BYTES];
static uint16_t g_weight[TYPE_IDS];
static app_t g_app;
static app_replay_t g_replayed;

static size_t heaviest_emit(const club_reactor_t *reactor) {
    size_t most = 0;
    for (size_t index = 0; index < reactor->n_emits; index++) {
        size_t weight = g_weight[reactor->emits[index]];
        most = weight > most ? weight : most;
    }
    return most;
}

static bool listed_before(const uint16_t *types, size_t upto, uint16_t type) {
    for (size_t index = 0; index < upto; index++) {
        if (types[index] == type) {
            return true;
        }
    }
    return false;
}

static void add_reactor(const club_reactor_t *reactor) {
    size_t own = (size_t)reactor->max_emit * (1u + heaviest_emit(reactor));
    for (size_t index = 0; index < reactor->n_in; index++) {
        if (!listed_before(reactor->in, index, reactor->in[index])) {
            g_weight[reactor->in[index]] = (uint16_t)(g_weight[reactor->in[index]] + own);
        }
    }
}

static void add_rank(unsigned rank) {
    for (size_t module = 0; module < app_n_modules; module++) {
        for (size_t index = 0; index < app_modules[module]->n_reactors; index++) {
            if (app_modules[module]->reactors[index].rank == rank) {
                add_reactor(&app_modules[module]->reactors[index]);
            }
        }
    }
}

static void weigh_types(void) {
    memset(g_weight, 0, sizeof g_weight);
    for (unsigned rank = RANKS; rank > 0; rank--) {
        add_rank(rank - 1u);
    }
}

static size_t registered_tools(void) {
    size_t tools = 0;
    for (size_t index = 0; index < app_n_toolsets; index++) {
        tools += app_toolsets[index]->n_tools;
    }
    return tools;
}

static void t_the_registry_appends_wave_three_in_the_contract_order(ctest_t *t) {
    static const club_module_t *const modules[] = {&alerts_module,  &cardpay_module,  &wallet_module,
                                                   &payreq_module,  &vivasync_module, &invoices_module};
    static const club_toolset_t *const toolsets[] = {&alerttool_toolset, &banktool_toolset, &invtool_toolset};
    CHECK_EQ_U64(t, app_n_modules, MODULES);
    CHECK_EQ_U64(t, app_n_toolsets, TOOLSETS);
    CHECK_EQ_U64(t, app_n_adapters, ADAPTERS);
    CHECK_EQ_U64(t, app_n_families, TOOLSETS);
    CHECK_EQ_U64(t, registered_tools(), TOOLS);
    for (size_t index = 0; index < sizeof modules / sizeof modules[0]; index++) {
        CHECK(t, app_modules[WAVE3_MODULES_FROM + index] == modules[index]);
    }
    for (size_t index = 0; index < sizeof toolsets / sizeof toolsets[0]; index++) {
        CHECK(t, app_toolsets[WAVE3_TOOLSETS_FROM + index] == toolsets[index]);
    }
    CHECK(t, app_adapters[ADAPTERS - 1] == &viva_adapter);
}

static void t_the_registry_appends_the_first_books_round_in_the_contract_order(ctest_t *t) {
    CHECK_EQ_U64(t, app_n_modules, MODULES);
    CHECK_EQ_U64(t, app_n_toolsets, TOOLSETS);
    CHECK(t, app_modules[WAVE4_MODULES_FROM] == &monthend_module);
    CHECK(t, app_modules[WAVE4_MODULES_FROM + 1] == &bankbook_module);
    CHECK(t, app_toolsets[WAVE4_TOOLSETS_FROM] == &booktool_toolset);
    CHECK(t, registered_tools() <= APP_TOOLS_MAX);
    CHECK(t, app_n_families <= APP_TOOLSETS_MAX);
}

static void t_the_registry_appends_the_monthend_round_in_the_contract_order(ctest_t *t) {
    CHECK(t, app_modules[MONTHEND_MODULES_FROM] == &recon_module);
    CHECK(t, app_modules[MONTHEND_MODULES_FROM + 1] == &fiscal_module);
    CHECK(t, app_modules[MONTHEND_MODULES_FROM + 2] == &monthcheck_module);
    CHECK(t, app_toolsets[MONTHEND_TOOLSET_AT] == &closetool_toolset);
}

static void t_the_registry_appends_the_labour_round_last(ctest_t *t) {
    CHECK(t, app_modules[LABOUR_MODULE_AT] == &contracts_module);
    CHECK(t, app_toolsets[LABOUR_TOOLSET_AT] == &labourtool_toolset);
    CHECK_EQ_U64(t, LABOUR_MODULE_AT + 1u, MODULES);
    CHECK_EQ_U64(t, LABOUR_TOOLSET_AT + 1u, TOOLSETS);
}

static void t_the_full_registry_opens_through_hub_open(ctest_t *t) {
    CHECK(t, hub_memory_bytes(app_modules, app_n_modules) <= APP_SLICE_BYTES);
    CHECK_EQ_I64(t, hub_open(&g_hub, app_modules, app_n_modules, g_slices, sizeof g_slices, &g_report), HUB_OK);
    CHECK(t, hub_slice(&g_hub, VIVA_SLICE) != NULL);
    CHECK(t, hub_slice(&g_hub, INVOICES_TEXTS_SLICE) != NULL);
    CHECK(t, hub_slice(&g_hub, NOTIFY_NOTES_SLICE) != NULL);
    CHECK(t, hub_slice(&g_hub, MONTHEND_SLICE) != NULL);
    CHECK(t, hub_slice(&g_hub, BANKBOOK_SLICE) != NULL);
    CHECK(t, hub_slice(&g_hub, RECON_SLICE) != NULL);
    CHECK(t, hub_slice(&g_hub, FISCAL_SLICE) != NULL);
    CHECK(t, hub_slice(&g_hub, CONTRACTS_SLICE) != NULL);
}

static void t_the_tick_weighs_twenty_two_within_the_effects_cap(ctest_t *t) {
    weigh_types();
    CHECK_EQ_U64(t, g_weight[CLUB_TICK], TICK_WEIGHT);
    CHECK_EQ_U64(t, g_weight[CLUB_SYNC_NOW], SYNC_NOW_WEIGHT);
    CHECK(t, g_weight[CLUB_TICK] <= RX_EFFECTS_CAP);
    CHECK(t, g_weight[CLUB_NET_DONE] <= RX_EFFECTS_CAP);
}

static bool opened_with(const char *extra) {
    fxn_reset();
    fxn_record_authorization_presence_only(true);
    if (!fx_start() || !fx_credentials_with_access(&g_app, "log", extra)) {
        return false;
    }
    app_use_https(&g_app, fxn_https());
    app_use_clocks(&g_app, fx_mono(), fx_wall());
    return app_open(&g_app, fx_fs(), NULL, 0, &g_replayed) == APP_OK && fxn_take_keys(&g_app);
}

static int64_t wall_now(void) {
    ports_wall_t wall = fx_wall();
    ports_wall_time_t now = {0, 0};
    return wall.ops->now_utc(wall.ctx, &now) == PORTS_WALL_OK ? now.sec : 0;
}

static bool run_seconds(uint32_t seconds) {
    for (uint32_t slot = 0; slot <= seconds; slot++) {
        if (app_tick(&g_app, wall_now(), fx_mono_now()) != APP_OK) {
            return false;
        }
        while (app_net_pending(&g_app)) {
            if (app_net_turn(&g_app, fx_mono(), fx_wall()) != APP_OK) {
                return false;
            }
        }
        if (slot < seconds) {
            fx_advance(SECOND_MS);
        }
    }
    return true;
}

static const viva_slice_t *viva_sync(void) {
    size_t bytes = 0;
    const void *slice = app_slice(&g_app, VIVA_SLICE, &bytes);
    return bytes == sizeof(viva_slice_t) ? slice : NULL;
}

static const notify_slice_t *notifications(void) {
    size_t bytes = 0;
    const void *slice = app_slice(&g_app, NOTIFY_SLICE, &bytes);
    return bytes == sizeof(notify_slice_t) ? slice : NULL;
}

static bool holds(core_str_t text, const char *want) {
    size_t len = strlen(want);
    for (size_t at = 0; len <= text.len && at <= text.len - len; at++) {
        if (memcmp(text.ptr + at, want, len) == 0) {
            return true;
        }
    }
    return false;
}

static void t_without_viva_keys_the_app_starts_and_viva_is_not_configured(ctest_t *t) {
    const viva_slice_t *sync;
    core_str_t status;
    CHECK(t, opened_with(""));
    CHECK(t, run_seconds(MINUTE_S));
    CHECK(t, !app_take_fault(&g_app));
    CHECK_EQ_U64(t, fxn_calls(), 0);
    sync = viva_sync();
    CHECK(t, sync != NULL && sync->not_configured == 1);
    CHECK(t, sync != NULL && sync->failing_since_utc == 0 && sync->fail_streak == 0);
    CHECK(t, notifications() != NULL && notifications()->n_records == 0);
    status = fx_act_as(&g_app, k_ana, "sync", "status", "{}");
    CHECK(t, fx_text_starts(status, "4 outside systems.\n"));
    CHECK(t, holds(fx_tool_text(status), "\nviva: last successful pull never; last failure "));
    CHECK(t, holds(fx_tool_text(status), ": not configured; waiting changes 0; failed changes 0; idle.\n"));
}

static void t_with_viva_keys_the_first_call_reads_the_wallets(ctest_t *t) {
    fxn_answer_t script[] = {{APP_HTTPS_OK, HTTP_OK, k_no_wallets, sizeof k_no_wallets - 1u, 0}};
    const fxn_seen_t *seen;
    CHECK(t, opened_with(k_viva_keys));
    fxn_script(script, 1);
    CHECK(t, run_seconds(0));
    CHECK(t, !app_take_fault(&g_app));
    CHECK_EQ_U64(t, fxn_calls(), 1);
    CHECK(t, !fxn_overcalled());
    seen = fxn_seen(0);
    CHECK(t, seen != NULL);
    CHECK_EQ_STR(t, seen->method, "GET");
    CHECK_EQ_STR(t, seen->host, "www.vivapayments.com");
    CHECK_EQ_STR(t, seen->path, "/api/wallets");
    CHECK(t, seen->authorized && !seen->bearer);
    CHECK(t, viva_sync() != NULL && viva_sync()->not_configured == 0);
}

static void t_an_account_added_through_books_is_logged_and_listed(ctest_t *t) {
    static const char account[] = "{\"label\":\"pay-main\",\"kind\":\"payment_institution\",\"currency\":"
                                  "\"EUR\",\"opened_date\":\"2026-01-05\"}";
    uint64_t before;
    core_str_t reply;
    CHECK(t, opened_with(""));
    before = fx_file_size(app_log_name());
    reply = fx_act_as(&g_app, k_ana, "books", "set_account", account);
    CHECK(t, !fx_tool_error(reply));
    CHECK(t, fx_text_starts(reply, "Added account 1 pay-main.\n"));
    CHECK(t, fx_file_size(app_log_name()) > before);
    reply = fx_act_as(&g_app, k_ana, "books", "accounts", "{}");
    CHECK(t, !fx_tool_error(reply));
    CHECK(t, holds(fx_tool_text(reply), "pay-main"));
}

static void t_a_device_added_through_monthend_is_logged_and_listed(ctest_t *t) {
    static const char device[] = "{\"label\":\"bar-1\",\"vendor\":\"daisy\",\"register\":\"bar\",\"mirror\":\"pos\","
                                 "\"pos_register\":2,\"serial\":\"XB000101\",\"fiscal_memory\":\"50000101\","
                                 "\"from_date\":\"2025-06-01\"}";
    uint64_t before;
    core_str_t reply;
    CHECK(t, opened_with(""));
    before = fx_file_size(app_log_name());
    reply = fx_act_as(&g_app, k_ana, "monthend", "set_device", device);
    CHECK(t, !fx_tool_error(reply));
    CHECK(t, fx_text_starts(reply, "Added device 1 bar-1."));
    CHECK(t, fx_file_size(app_log_name()) > before);
    reply = fx_act_as(&g_app, k_ana, "monthend", "devices", "{}");
    CHECK(t, !fx_tool_error(reply));
    CHECK(t, holds(fx_tool_text(reply), "bar-1"));
}

static void t_a_contract_recorded_through_labour_is_logged_and_listed(ctest_t *t) {
    static const char contract[] = "{\"person\":1,\"kind\":\"part_time\",\"daily_hours\":4,"
                                   "\"start_date\":\"2026-10-01\"}";
    uint64_t before;
    core_str_t reply;
    CHECK(t, opened_with(""));
    before = fx_file_size(app_log_name());
    reply = fx_act_as(&g_app, k_ana, "labour", "set_contract", contract);
    CHECK(t, !fx_tool_error(reply));
    CHECK(t, fx_text_starts(reply, "Added contract 1 for "));
    CHECK(t, fx_file_size(app_log_name()) > before);
    reply = fx_act_as(&g_app, k_ana, "labour", "contracts", "{}");
    CHECK(t, !fx_tool_error(reply));
    CHECK(t, holds(fx_tool_text(reply), "Contract 1 | "));
}

CTEST_SUITE("app_full_registry",
            {"the_registry_appends_wave_three_in_the_contract_order",
             t_the_registry_appends_wave_three_in_the_contract_order},
            {"the_registry_appends_the_first_books_round_in_the_contract_order",
             t_the_registry_appends_the_first_books_round_in_the_contract_order},
            {"an_account_added_through_books_is_logged_and_listed",
             t_an_account_added_through_books_is_logged_and_listed},
            {"the_registry_appends_the_monthend_round_in_the_contract_order",
             t_the_registry_appends_the_monthend_round_in_the_contract_order},
            {"the_registry_appends_the_labour_round_last", t_the_registry_appends_the_labour_round_last},
            {"a_device_added_through_monthend_is_logged_and_listed",
             t_a_device_added_through_monthend_is_logged_and_listed},
            {"a_contract_recorded_through_labour_is_logged_and_listed",
             t_a_contract_recorded_through_labour_is_logged_and_listed},

            {"the_full_registry_opens_through_hub_open", t_the_full_registry_opens_through_hub_open},
            {"the_tick_weighs_twenty_two_within_the_effects_cap", t_the_tick_weighs_twenty_two_within_the_effects_cap},
            {"without_viva_keys_the_app_starts_and_viva_is_not_configured",
             t_without_viva_keys_the_app_starts_and_viva_is_not_configured},
            {"with_viva_keys_the_first_call_reads_the_wallets", t_with_viva_keys_the_first_call_reads_the_wallets})
