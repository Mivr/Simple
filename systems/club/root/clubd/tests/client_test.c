#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"
#include "systems/club/root/clubd/clubd.h"
#include "systems/club/root/clubd/tests/lisfx.h"

typedef enum { SERVICE_NONE = 0, SERVICE_POLLS, SERVICE_WRONG_NONCE_FIRST } service_t;

static app_t g_app;
static app_replay_t g_replayed;
static clubd_client_t g_client;
static service_t g_service;
static size_t g_waits;
static uint64_t g_last_deadline;

static void wait_until(void *ctx, uint64_t deadline_ms) {
    (void)ctx;
    g_waits++;
    g_last_deadline = deadline_ms;
    if (fx_mono_now() < deadline_ms) {
        fx_advance(deadline_ms - fx_mono_now());
    }
    if (g_service == SERVICE_WRONG_NONCE_FIRST && g_waits == 1) {
        (void)fx_write_raw("import.result", "7 imported: commands 9, facts appended 9, rejected 9\n", 53);
    }
    if (g_service != SERVICE_NONE && g_waits == 3) {
        (void)app_import_poll(&g_app, fx_mono_now());
    }
}

static bool started(service_t service) {
    ev_t put = fxn_put(6, 60);
    fxn_reset();
    lisfx_reset();
    if (!fx_start()) {
        return false;
    }
    fx_advance(41000);
    fx_clear();
    fx_push(&put);
    g_service = service;
    g_waits = 0;
    g_client.fs = fx_fs();
    g_client.mono = fx_mono();
    g_client.wait_ctx = NULL;
    g_client.wait_until = wait_until;
    g_client.say = lisfx_say();
    return fx_write_records("one.bin") && fx_access_log(&g_app) &&
           app_open(&g_app, fx_fs(), NULL, 0, &g_replayed) == APP_OK;
}

static bool gone(core_str_t name) {
    return fx_file_size(name) == UINT64_MAX;
}

static void t_the_client_prints_the_line_of_the_service_and_exits_0(ctest_t *t) {
    CHECK(t, started(SERVICE_POLLS));
    CHECK_EQ_I64(t, clubd_import(&g_client, core_str_from_cstr("one.bin")), CLUBD_EXIT_OK);
    CHECK_EQ_U64(t, lisfx_lines(), 1);
    CHECK_EQ_STR(t, lisfx_line(0), "imported: commands 1, facts appended 1, rejected 0");
    CHECK(t, !lisfx_line_was_error(0));
    CHECK_EQ_U64(t, g_waits, 3);
    CHECK_EQ_U64(t, fxn_records(&g_app)->values[6], 60);
    CHECK(t, gone(app_import_result_name()) && gone(app_import_request_name()));
}

static void t_a_failure_line_goes_to_standard_error_and_exits_1(ctest_t *t) {
    CHECK(t, started(SERVICE_POLLS));
    CHECK_EQ_I64(t, clubd_import(&g_client, core_str_from_cstr("absent.bin")), CLUBD_EXIT_FAIL);
    CHECK_EQ_STR(t, lisfx_line(0), "clubd: import stopped: no such file in the data directory after commands 0, "
                                   "facts appended 0, rejected 0");
    CHECK(t, lisfx_line_was_error(0));
}

static void t_a_result_of_another_client_is_not_taken(ctest_t *t) {
    CHECK(t, started(SERVICE_WRONG_NONCE_FIRST));
    CHECK(t, fx_write_raw("import.result", "5 imported: commands 8, facts appended 8, rejected 8\n", 53));
    CHECK_EQ_I64(t, clubd_import(&g_client, core_str_from_cstr("one.bin")), CLUBD_EXIT_OK);
    CHECK_EQ_STR(t, lisfx_line(0), "imported: commands 1, facts appended 1, rejected 0");
    CHECK_EQ_U64(t, g_waits, 3);
}

static void t_without_a_service_the_client_gives_up_after_300_s(ctest_t *t) {
    uint64_t start;
    CHECK(t, started(SERVICE_NONE));
    start = fx_mono_now();
    CHECK_EQ_I64(t, clubd_import(&g_client, core_str_from_cstr("one.bin")), CLUBD_EXIT_FAIL);
    CHECK_EQ_U64(t, g_waits, APP_IMPORT_WAIT_MS / APP_IMPORT_POLL_MS);
    CHECK_EQ_U64(t, g_last_deadline, start + APP_IMPORT_WAIT_MS);
    CHECK(t, gone(app_import_request_name()));
    CHECK_EQ_STR(t, lisfx_line(0), "clubd: the running service did not answer within 300 s; is clubd serve running "
                                   "on this directory?");
    CHECK_EQ_I64(t, app_import_poll(&g_app, fx_mono_now()), APP_OK);
    CHECK_EQ_U64(t, fxn_records(&g_app)->n_stored, 0);
}

static void t_a_name_that_cannot_be_sent_prints_the_name_line_at_once(ctest_t *t) {
    static const char newline[] = "one\n.bin";
    char long_name[PORTS_KFS_NAME_MAX + 1];
    memset(long_name, 'n', sizeof long_name);
    CHECK(t, started(SERVICE_POLLS));
    CHECK_EQ_I64(t, clubd_import(&g_client, (core_str_t){newline, sizeof newline - 1u}), CLUBD_EXIT_FAIL);
    CHECK_EQ_I64(t, clubd_import(&g_client, (core_str_t){long_name, sizeof long_name}), CLUBD_EXIT_FAIL);
    CHECK_EQ_I64(t, clubd_import(&g_client, (core_str_t){"", 0}), CLUBD_EXIT_FAIL);
    CHECK_EQ_U64(t, g_waits, 0);
    CHECK(t, gone(app_import_request_name()));
    CHECK_EQ_U64(t, lisfx_lines(), 3);
    CHECK_EQ_STR(t, lisfx_line(2), "clubd: import stopped: not a valid file name in the data directory after commands "
                                   "0, facts appended 0, rejected 0");
}

static void t_the_request_names_the_nonce_and_the_file(ctest_t *t) {
    char got[64];
    size_t n = 0;
    ports_kfs_t fs;
    CHECK(t, started(SERVICE_NONE));
    g_client.wait_until = NULL;
    fs = fx_fs();
    CHECK(t, fs.ops->replace(fs.ctx, app_import_result_name(), "x", 1, 0600) == PORTS_KFS_OK);
    g_service = SERVICE_NONE;
    g_client.wait_until = wait_until;
    CHECK_EQ_I64(t, clubd_import(&g_client, core_str_from_cstr("one.bin")), CLUBD_EXIT_FAIL);
    CHECK(t, gone(app_import_result_name()));
    CHECK(t, fs.ops->read_all(fs.ctx, app_import_request_name(), got, sizeof got, &n) == PORTS_KFS_E_NOT_FOUND);
    CHECK_EQ_STR(t, g_client.request, "41001 one.bin\n");
}

CTEST_SUITE("clubd_client",
            {"the_client_prints_the_line_of_the_service_and_exits_0",
             t_the_client_prints_the_line_of_the_service_and_exits_0},
            {"a_failure_line_goes_to_standard_error_and_exits_1", t_a_failure_line_goes_to_standard_error_and_exits_1},
            {"a_result_of_another_client_is_not_taken", t_a_result_of_another_client_is_not_taken},
            {"without_a_service_the_client_gives_up_after_300_s", t_without_a_service_the_client_gives_up_after_300_s},
            {"a_name_that_cannot_be_sent_prints_the_name_line_at_once",
             t_a_name_that_cannot_be_sent_prints_the_name_line_at_once},
            {"the_request_names_the_nonce_and_the_file", t_the_request_names_the_nonce_and_the_file})
