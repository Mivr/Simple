#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/appfx.h"

enum { NOW_MS = 500000 };

static app_t g_app;
static app_replay_t g_replayed;
static char g_result[512];
static size_t g_result_len;

static bool opened_with_a_file(void) {
    if (!fx_start()) {
        return false;
    }
    fx_clear();
    fx_brand(1, "Invented Collective", "https://events.example/e/");
    fx_event(1, fx_now() + 86400, fx_now() + 90000, 1, "Invented Night");
    return fx_write_records("night.bin") && fx_access_log(&g_app) &&
           app_open(&g_app, fx_fs(), NULL, 0, &g_replayed) == APP_OK;
}

static bool request(const char *text) {
    return fx_write_raw("import.request", text, strlen(text));
}

static bool read_result(void) {
    ports_kfs_t fs = fx_fs();
    g_result_len = 0;
    return fs.ops->read_all(fs.ctx, app_import_result_name(), g_result, sizeof g_result, &g_result_len) ==
           PORTS_KFS_OK;
}

static bool result_is(const char *want) {
    return read_result() && core_str_eq((core_str_t){g_result, g_result_len}, core_str_from_cstr(want));
}

static bool gone(core_str_t name) {
    return fx_file_size(name) == UINT64_MAX;
}

static void t_a_request_is_imported_and_answered_with_the_offline_line(ctest_t *t) {
    CHECK(t, opened_with_a_file());
    CHECK(t, request("499000 night.bin\n"));
    CHECK_EQ_I64(t, app_import_poll(&g_app, NOW_MS), APP_OK);
    CHECK(t, result_is("499000 imported: commands 4, facts appended 4, rejected 0\n"));
    CHECK(t, gone(app_import_request_name()));
    CHECK_EQ_I64(t, app_import_poll(&g_app, NOW_MS), APP_OK);
    CHECK(t, result_is("499000 imported: commands 4, facts appended 4, rejected 0\n"));
    CHECK(t, request("499500 night.bin\n"));
    CHECK_EQ_I64(t, app_import_poll(&g_app, NOW_MS), APP_OK);
    CHECK(t, result_is("499500 imported: commands 4, facts appended 0, rejected 0\n"));
}

static void t_no_request_does_nothing(ctest_t *t) {
    uint64_t syncs;
    CHECK(t, opened_with_a_file());
    syncs = fx_fsyncs();
    CHECK_EQ_I64(t, app_import_poll(&g_app, NOW_MS), APP_OK);
    CHECK(t, gone(app_import_result_name()));
    CHECK_EQ_U64(t, fx_fsyncs(), syncs);
}

static void t_a_missing_file_and_the_log_name_answer_the_offline_failure_lines(ctest_t *t) {
    CHECK(t, opened_with_a_file());
    CHECK(t, request("499000 absent.bin\n"));
    CHECK_EQ_I64(t, app_import_poll(&g_app, NOW_MS), APP_OK);
    CHECK(t, result_is("499000 clubd: import stopped: no such file in the data directory after commands 0, facts "
                       "appended 0, rejected 0\n"));
    CHECK(t, request("499001 club.dlog\n"));
    CHECK_EQ_I64(t, app_import_poll(&g_app, NOW_MS), APP_OK);
    CHECK(t, result_is("499001 clubd: import stopped: not a valid file name in the data directory after "
                       "commands 0, facts appended 0, rejected 0\n"));
    CHECK(t, request("499002 ../night.bin\n"));
    CHECK_EQ_I64(t, app_import_poll(&g_app, NOW_MS), APP_OK);
    CHECK(t, result_is("499002 clubd: import stopped: not a valid file name in the data directory after "
                       "commands 0, facts appended 0, rejected 0\n"));
}

static void t_a_bad_request_file_is_removed_and_not_answered(ctest_t *t) {
    static const char *const bad[] = {"night.bin\n",       "499000night.bin\n", "499000 night.bin",
                                      "0 night.bin\n",      "0499000 night.bin\n", "",
                                      "99999999999999999999999 night.bin\n", "499000 two\nlines\n"};
    CHECK(t, opened_with_a_file());
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        CHECK(t, request(bad[i]));
        CHECK_EQ_I64(t, app_import_poll(&g_app, NOW_MS), APP_E_FORMAT);
        CHECK(t, gone(app_import_request_name()));
        CHECK(t, gone(app_import_result_name()));
    }
    memset(g_result, '1', 200);
    CHECK(t, fx_write_raw("import.request", g_result, 200));
    CHECK_EQ_I64(t, app_import_poll(&g_app, NOW_MS), APP_E_FORMAT);
    CHECK(t, gone(app_import_request_name()));
    CHECK_EQ_U64(t, fx_file_size(app_log_name()), DLOG_HDR_BYTES);
}

static void t_a_stale_request_of_a_dead_client_is_removed_and_not_run(ctest_t *t) {
    CHECK(t, opened_with_a_file());
    CHECK(t, request("199999 night.bin\n"));
    CHECK_EQ_I64(t, app_import_poll(&g_app, NOW_MS), APP_E_STALE);
    CHECK(t, gone(app_import_request_name()));
    CHECK(t, gone(app_import_result_name()));
    CHECK(t, request("500001 night.bin\n"));
    CHECK_EQ_I64(t, app_import_poll(&g_app, NOW_MS), APP_E_STALE);
    CHECK_EQ_U64(t, fx_file_size(app_log_name()), DLOG_HDR_BYTES);
    CHECK(t, request("200000 night.bin\n"));
    CHECK_EQ_I64(t, app_import_poll(&g_app, NOW_MS), APP_OK);
    CHECK(t, result_is("200000 imported: commands 4, facts appended 4, rejected 0\n"));
}

static void t_a_failed_append_writes_the_result_then_stops(ctest_t *t) {
    CHECK(t, opened_with_a_file());
    CHECK(t, request("499000 night.bin\n"));
    CHECK(t, fx_arm(SIMFS_FAULT_FSYNC_IO, 3));
    CHECK_EQ_I64(t, app_import_poll(&g_app, NOW_MS), APP_E_LOG);
    CHECK(t, result_is("499000 clubd: import stopped: appending to the event log failed after commands 1, facts "
                       "appended 1, rejected 0\n"));
}

static void t_the_line_is_the_one_of_the_offline_import(ctest_t *t) {
    app_import_t counts = {3, 2, 1};
    char mem[APP_IMPORT_LINE_MAX];
    core_buf_t b;
    CHECK(t, core_buf_init(&b, mem, sizeof mem) && app_import_line(APP_OK, &counts, &b));
    CHECK_EQ_STR(t, core_buf_cstr(&b), "imported: commands 3, facts appended 2, rejected 1");
    CHECK(t, core_buf_init(&b, mem, sizeof mem) && app_import_line(APP_E_FORMAT, &counts, &b));
    CHECK_EQ_STR(t, core_buf_cstr(&b), "clubd: import stopped: the file is not a whole number of 96-byte command "
                                       "records after commands 3, facts appended 2, rejected 1");
    CHECK(t, !app_import_line(APP_OK, NULL, &b));
    CHECK_EQ_STR(t, app_rc_text((app_rc_t)99), "unknown error");
    CHECK_EQ_STR(t, app_rc_text(APP_E_STALE), "the import request was older than the wait of its client");
}

CTEST_SUITE("app_import_poll",
            {"a_request_is_imported_and_answered_with_the_offline_line",
             t_a_request_is_imported_and_answered_with_the_offline_line},
            {"no_request_does_nothing", t_no_request_does_nothing},
            {"a_missing_file_and_the_log_name_answer_the_offline_failure_lines",
             t_a_missing_file_and_the_log_name_answer_the_offline_failure_lines},
            {"a_bad_request_file_is_removed_and_not_answered", t_a_bad_request_file_is_removed_and_not_answered},
            {"a_stale_request_of_a_dead_client_is_removed_and_not_run",
             t_a_stale_request_of_a_dead_client_is_removed_and_not_run},
            {"a_failed_append_writes_the_result_then_stops", t_a_failed_append_writes_the_result_then_stops},
            {"the_line_is_the_one_of_the_offline_import", t_the_line_is_the_one_of_the_offline_import})
