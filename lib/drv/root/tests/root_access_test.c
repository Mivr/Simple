#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"

enum { KEPT_BYTES = 160 };

static edge_access_config seen_edge;
static bool seen;
static char kept[5][KEPT_BYTES];

static bool kept_is(uint32_t index, const char *text) {
    return strcmp(kept[index], text) == 0;
}

static void keep_text(uint32_t index, core_str_t text) {
    memset(kept[index], 0, KEPT_BYTES);
    if (text.ptr != NULL && text.len < KEPT_BYTES) memcpy(kept[index], text.ptr, text.len);
}

static void keep_access(uint32_t turn) {
    (void)turn;
    if (seen || !fx_memory.listening) return;
    seen = true;
    seen_edge = fx_memory.access.edge;
    keep_text(0, seen_edge.issuer);
    keep_text(1, seen_edge.audience);
    keep_text(2, seen_edge.reader_client_id);
    keep_text(3, fx_memory.access.host);
    keep_text(4, seen_edge.origins[0]);
}

static int serve_with(const char *credentials) {
    root_fx_reset();
    seen = false;
    fx_on_turn = keep_access;
    if (credentials != NULL && !fx_write_credentials(credentials)) return -100;
    return fx_serve(2);
}

static void refused_with(ctest_t *test, const char *credentials, const char *line) {
    CHECK_EQ_I64(test, serve_with(credentials), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error(line));
    CHECK_EQ_U64(test, fx_opens, 1);
    CHECK_EQ_U64(test, fx_lock_acquires, 0);
    CHECK(test, fx_store_zero());
}

static void t_each_missing_or_bad_value_is_named(ctest_t *test) {
    refused_with(test, "ACCESS_AUDIENCE=demo-audience\n", "demo: the credentials file lacks ACCESS_ISSUER");
    refused_with(test, "ACCESS_ISSUER=https://issuer.example\n", "demo: the credentials file lacks ACCESS_AUDIENCE");
    refused_with(test, "ACCESS_ISSUER=https://issuer.example\nACCESS_AUDIENCE=demo-audience\nACCESS_MODE=audit\n",
                 "demo: ACCESS_MODE must be log or enforce");
    refused_with(test, "ACCESS_ISSUER=http://issuer.example\nACCESS_AUDIENCE=demo-audience\n",
                 "demo: ACCESS_ISSUER must be https:// followed by a host name");
    refused_with(test, "ACCESS_ISSUER=https://\nACCESS_AUDIENCE=demo-audience\n",
                 "demo: ACCESS_ISSUER must be https:// followed by a host name");
    refused_with(test, "ACCESS_ISSUER=https://issuer.example\nACCESS_AUDIENCE=demo audience\n",
                 "demo: ACCESS_AUDIENCE must be 1 to 128 printable ASCII characters");
    refused_with(test, "ACCESS_ISSUER=https://issuer.example\nACCESS_AUDIENCE=demo-audience\n"
                       "ACCESS_READER_CLIENT_ID=demo reader\n",
                 "demo: ACCESS_READER_CLIENT_ID must be 1 to 128 printable ASCII characters");
}

static void t_an_overlong_audience_is_refused(ctest_t *test) {
    static char text[512];
    size_t used = 0;
    memset(text, 0, sizeof text);
    memcpy(text, "ACCESS_ISSUER=https://issuer.example\nACCESS_AUDIENCE=", 53);
    used = 53;
    memset(text + used, 'a', EDGETOKEN_AUDIENCE_MAX + 1u);
    used += EDGETOKEN_AUDIENCE_MAX + 1u;
    text[used] = '\n';
    refused_with(test, text, "demo: ACCESS_AUDIENCE must be 1 to 128 printable ASCII characters");
    text[used - 1u] = '\n';
    text[used] = '\0';
    CHECK_EQ_I64(test, serve_with(text), ROOT_EXIT_OK);
}

static void t_no_credentials_word_means_no_issuer(ctest_t *test) {
    static const char *const words[] = {"demo", "serve", "--dir", "/srv/demo", "--port", "8080"};
    root_fx_reset();
    CHECK_EQ_I64(test, fx_run_words(words, 6), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: the credentials file lacks ACCESS_ISSUER"));
    CHECK_EQ_U64(test, fx_opens, 0);
}

static void t_an_unreadable_credentials_file_is_refused(ctest_t *test) {
    static const char *const missing[] = {"demo", "serve", "--dir", "/srv/demo", "--port", "8080",
                                          "--credentials", "/etc/demo/absent"};
    static const char *const dir_only[] = {"demo", "serve", "--dir", "/srv/demo", "--port", "8080",
                                           "--credentials", "/etc/demo/"};
    root_fx_reset();
    CHECK_EQ_I64(test, fx_run_words(missing, 8), ROOT_EXIT_FAILED);
    CHECK(test, fx_line_count() >= 1);
    CHECK(test, fx_line_at(0)->error && strncmp(fx_line_at(0)->text, "demo: ", 6) == 0);
    CHECK(test, fx_store_zero());
    root_fx_reset();
    CHECK_EQ_I64(test, fx_run_words(dir_only, 8), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: cannot read the credentials file"));
    CHECK_EQ_U64(test, fx_opens, 0);
    root_fx_reset();
    fx_refused_place = ROOT_PLACE_CREDENTIALS;
    CHECK_EQ_I64(test, fx_serve(2), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: cannot read the credentials file"));
}

static void t_the_credentials_directory_is_split_from_the_name(ctest_t *test) {
    static const char *const bare[] = {"demo", "serve", "--dir", "/srv/demo", "--port", "8080",
                                       "--credentials", "credentials"};
    static const char *const rooted[] = {"demo", "serve", "--dir", "/srv/demo", "--port", "8080",
                                         "--credentials", "/credentials"};
    CHECK_EQ_I64(test, serve_with(NULL), ROOT_EXIT_OK);
    CHECK_EQ_STR(test, fx_credentials_dir, "/etc/demo");
    root_fx_reset();
    fx_turns_left = 2;
    CHECK_EQ_I64(test, fx_run_words(bare, 8), ROOT_EXIT_OK);
    CHECK_EQ_STR(test, fx_credentials_dir, ".");
    root_fx_reset();
    fx_turns_left = 2;
    CHECK_EQ_I64(test, fx_run_words(rooted, 8), ROOT_EXIT_OK);
    CHECK_EQ_STR(test, fx_credentials_dir, "/");
}

static void t_the_access_values_reach_the_socket_driver(ctest_t *test) {
    static const char *const words[] = {"demo", "serve", "--dir", "/srv/demo", "--port", "8080", "--origin",
                                        "https://app.example", "--credentials", "/etc/demo/credentials"};
    root_fx_reset();
    seen = false;
    fx_on_turn = keep_access;
    CHECK(test, fx_write_credentials("ACCESS_ISSUER=https://issuer.example\nACCESS_AUDIENCE=demo-audience\n"
                                     "ACCESS_READER_CLIENT_ID=demo-reader\nACCESS_MODE=log\n"));
    fx_turns_left = 2;
    CHECK_EQ_I64(test, fx_run_words(words, 10), ROOT_EXIT_OK);
    CHECK(test, seen);
    CHECK(test, kept_is(0, "https://issuer.example"));
    CHECK(test, kept_is(1, "demo-audience"));
    CHECK(test, kept_is(2, "demo-reader"));
    CHECK(test, kept_is(3, "issuer.example"));
    CHECK_EQ_U64(test, seen_edge.mode, ROOT_MODE_LOG);
    CHECK_EQ_U64(test, seen_edge.origin_count, 1);
    CHECK(test, kept_is(4, "https://app.example"));
}

static void t_the_mode_defaults_to_enforce(ctest_t *test) {
    CHECK_EQ_I64(test, serve_with("ACCESS_ISSUER=https://issuer.example\nACCESS_AUDIENCE=demo-audience\n"), ROOT_EXIT_OK);
    CHECK(test, seen);
    CHECK_EQ_U64(test, seen_edge.mode, ROOT_MODE_ENFORCE);
    CHECK_EQ_U64(test, seen_edge.reader_client_id.len, 0);
}

CTEST_SUITE("root_access",
            {"each_missing_or_bad_value_is_named", t_each_missing_or_bad_value_is_named},
            {"an_overlong_audience_is_refused", t_an_overlong_audience_is_refused},
            {"no_credentials_word_means_no_issuer", t_no_credentials_word_means_no_issuer},
            {"an_unreadable_credentials_file_is_refused", t_an_unreadable_credentials_file_is_refused},
            {"the_credentials_directory_is_split_from_the_name", t_the_credentials_directory_is_split_from_the_name},
            {"the_access_values_reach_the_socket_driver", t_the_access_values_reach_the_socket_driver},
            {"the_mode_defaults_to_enforce", t_the_mode_defaults_to_enforce})
