#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/appfx.h"

enum { BIG = APP_CREDENTIALS_BYTES + 64 };

static app_t g_app;
static char g_why_mem[512];
static core_buf_t g_why;
static char g_file[BIG];

static app_rc_t load_text(const char *text, size_t n) {
    if (!fx_start() || !fx_write_raw("credentials", text, n) || !core_buf_init(&g_why, g_why_mem, sizeof g_why_mem)) {
        return APP_E_IO;
    }
    return app_load_credentials(&g_app, fx_fs(), core_str_from_cstr("credentials"), &g_why);
}

static app_rc_t load(const char *text) {
    return load_text(text, strlen(text));
}

static core_str_t value(const char *key) {
    club_config_t config = app_config(&g_app);
    return config.get(config.ctx, core_str_from_cstr(key));
}

static bool value_is(const char *key, const char *want) {
    return core_str_eq(value(key), core_str_from_cstr(want));
}

static bool why_is(const char *want) {
    return core_str_eq(core_buf_str(&g_why), core_str_from_cstr(want));
}

static bool why_hides(const char *secret) {
    return core_str_find(core_buf_str(&g_why), core_str_from_cstr(secret)) == CORE_NPOS;
}

static void t_keys_comments_empty_lines_and_a_last_line_without_lf(ctest_t *t) {
    CHECK_EQ_I64(t, load("# invented values\n\nEXAMPLE_HOST=pos.example.com\nEXAMPLE_TOKEN=fake= key ==\nB2=x"),
                 APP_OK);
    CHECK(t, value_is("EXAMPLE_HOST", "pos.example.com"));
    CHECK(t, value_is("EXAMPLE_TOKEN", "fake= key =="));
    CHECK(t, value_is("B2", "x"));
    CHECK(t, value("EXAMPLE_MISSING").ptr == NULL && value("EXAMPLE_MISSING").len == 0);
    CHECK(t, value("example_host").ptr == NULL);
    CHECK_EQ_U64(t, core_buf_len(&g_why), 0);
}

static void t_without_a_file_every_key_is_missing(ctest_t *t) {
    CHECK_EQ_I64(t, load("EXAMPLE_HOST=pos.example.com\n"), APP_OK);
    app_forget_credentials(&g_app);
    CHECK(t, value("EXAMPLE_HOST").ptr == NULL);
    CHECK(t, app_config(&g_app).get != NULL);
}

static void t_a_missing_file_cannot_be_read(ctest_t *t) {
    CHECK(t, fx_start() && core_buf_init(&g_why, g_why_mem, sizeof g_why_mem));
    CHECK_EQ_I64(t, app_load_credentials(&g_app, fx_fs(), core_str_from_cstr("nothing-here"), &g_why),
                 APP_E_CREDENTIALS);
    CHECK(t, why_is("cannot read the credentials file"));
    CHECK(t, core_buf_init(&g_why, g_why_mem, sizeof g_why_mem));
    CHECK_EQ_I64(t, app_load_credentials(&g_app, fx_fs(), core_str_from_cstr("../escape"), &g_why),
                 APP_E_CREDENTIALS);
    CHECK(t, why_is("cannot read the credentials file"));
    CHECK_EQ_I64(t, app_load_credentials(NULL, fx_fs(), core_str_from_cstr("x"), &g_why), APP_E_ARG);
    CHECK_EQ_I64(t, app_load_credentials(&g_app, fx_fs(), core_str_from_cstr("x"), NULL), APP_E_ARG);
}

static void t_a_file_larger_than_the_limit_is_refused(ctest_t *t) {
    memset(g_file, '#', sizeof g_file);
    CHECK_EQ_I64(t, load_text(g_file, APP_CREDENTIALS_BYTES), APP_OK);
    CHECK_EQ_I64(t, load_text(g_file, APP_CREDENTIALS_BYTES + 1u), APP_E_CREDENTIALS);
    CHECK(t, why_is("the credentials file is larger than 16384 bytes"));
}

static void t_a_malformed_line_names_its_number_and_no_bytes_of_it(ctest_t *t) {
    CHECK_EQ_I64(t, load("A=1\nfake-secret-without-key\n"), APP_E_CREDENTIALS);
    CHECK(t, why_is("the credentials file is invalid at line 2: the line is not KEY=VALUE with KEY of A-Z, 0-9 "
                    "and _ starting with a letter"));
    CHECK(t, why_hides("fake-secret"));
    CHECK(t, value("A").ptr == NULL);
    CHECK_EQ_I64(t, load("lower=fake-secret\n"), APP_E_CREDENTIALS);
    CHECK(t, why_hides("lower") && why_hides("fake-secret"));
    CHECK_EQ_I64(t, load("1KEY=v\n"), APP_E_CREDENTIALS);
    CHECK_EQ_I64(t, load("=v\n"), APP_E_CREDENTIALS);
    CHECK_EQ_I64(t, load("KEY-1=v\n"), APP_E_CREDENTIALS);
    CHECK_EQ_I64(t, load(" KEY=v\n"), APP_E_CREDENTIALS);
}

static void t_a_carriage_return_anywhere_is_refused(ctest_t *t) {
    CHECK_EQ_I64(t, load("A=1\r\n"), APP_E_CREDENTIALS);
    CHECK(t, why_is("the credentials file is invalid at line 1: the line holds a carriage return; lines end "
                    "with LF alone"));
    CHECK_EQ_I64(t, load("A=1\n# note\r\n"), APP_E_CREDENTIALS);
    CHECK(t, why_is("the credentials file is invalid at line 2: the line holds a carriage return; lines end "
                    "with LF alone"));
}

static void t_a_repeated_key_names_the_key_but_not_the_value(ctest_t *t) {
    CHECK_EQ_I64(t, load("EXAMPLE_TOKEN=fake-first\nEXAMPLE_TOKEN=fake-second\n"), APP_E_CREDENTIALS);
    CHECK(t, why_is("the credentials file is invalid at line 2: the key EXAMPLE_TOKEN is given twice"));
    CHECK(t, why_hides("fake-first") && why_hides("fake-second"));
    CHECK(t, value("EXAMPLE_TOKEN").ptr == NULL);
}

static void t_a_value_over_the_limit_names_the_key_but_not_the_value(ctest_t *t) {
    size_t n = 0;
    memcpy(g_file, "LONG=", 5);
    memset(g_file + 5, 'v', APP_CREDENTIAL_VALUE_MAX);
    n = 5u + APP_CREDENTIAL_VALUE_MAX;
    CHECK_EQ_I64(t, load_text(g_file, n), APP_OK);
    CHECK_EQ_U64(t, value("LONG").len, APP_CREDENTIAL_VALUE_MAX);
    g_file[n] = 'v';
    CHECK_EQ_I64(t, load_text(g_file, n + 1u), APP_E_CREDENTIALS);
    CHECK(t, why_is("the credentials file is invalid at line 1: the value of LONG is longer than 4096 bytes"));
    CHECK(t, why_hides("vv"));
}

static void t_an_empty_value_or_a_nul_names_the_key(ctest_t *t) {
    static const char nul[] = "KEY=fake\0secret\n";
    CHECK_EQ_I64(t, load("A=1\nEMPTY=\n"), APP_E_CREDENTIALS);
    CHECK(t, why_is("the credentials file is invalid at line 2: the value of EMPTY is empty"));
    CHECK_EQ_I64(t, load_text(nul, sizeof nul - 1u), APP_E_CREDENTIALS);
    CHECK(t, why_is("the credentials file is invalid at line 1: the value of KEY holds a NUL byte"));
    CHECK(t, why_hides("fake"));
}

static void t_keys_of_64_bytes_and_32_keys_are_the_limits(ctest_t *t) {
    core_buf_t b;
    CHECK(t, core_buf_init(&b, g_file, sizeof g_file));
    for (unsigned i = 0; i < APP_CREDENTIALS_KEYS; i++) {
        core_buf_put_str(&b, core_str_from_cstr("K"));
        core_buf_put_u64(&b, i);
        core_buf_put_str(&b, core_str_from_cstr("=v\n"));
    }
    CHECK_EQ_I64(t, load_text(g_file, core_buf_len(&b)), APP_OK);
    CHECK(t, value_is("K31", "v"));
    core_buf_put_str(&b, core_str_from_cstr("K32=v\n"));
    CHECK_EQ_I64(t, load_text(g_file, core_buf_len(&b)), APP_E_CREDENTIALS);
    CHECK(t, why_is("the credentials file is invalid at line 33: it has more than 32 keys"));
    memset(g_file, 'K', 64);
    memcpy(g_file + 64, "=v", 2);
    CHECK_EQ_I64(t, load_text(g_file, 66), APP_OK);
    memset(g_file, 'K', 65);
    memcpy(g_file + 65, "=v", 2);
    CHECK_EQ_I64(t, load_text(g_file, 67), APP_E_CREDENTIALS);
}

CTEST_SUITE("app_credentials",
            {"keys_comments_empty_lines_and_a_last_line_without_lf",
             t_keys_comments_empty_lines_and_a_last_line_without_lf},
            {"without_a_file_every_key_is_missing", t_without_a_file_every_key_is_missing},
            {"a_missing_file_cannot_be_read", t_a_missing_file_cannot_be_read},
            {"a_file_larger_than_the_limit_is_refused", t_a_file_larger_than_the_limit_is_refused},
            {"a_malformed_line_names_its_number_and_no_bytes_of_it",
             t_a_malformed_line_names_its_number_and_no_bytes_of_it},
            {"a_carriage_return_anywhere_is_refused", t_a_carriage_return_anywhere_is_refused},
            {"a_repeated_key_names_the_key_but_not_the_value", t_a_repeated_key_names_the_key_but_not_the_value},
            {"a_value_over_the_limit_names_the_key_but_not_the_value",
             t_a_value_over_the_limit_names_the_key_but_not_the_value},
            {"an_empty_value_or_a_nul_names_the_key", t_an_empty_value_or_a_nul_names_the_key},
            {"keys_of_64_bytes_and_32_keys_are_the_limits", t_keys_of_64_bytes_and_32_keys_are_the_limits})
