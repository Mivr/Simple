#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/tests/kit.h"
#include "ctest/ctest.h"

enum { LONG_BYTES = 129 };

static char *const serve_words[] = {"--dir", "/srv/clubd", "--port", "8080", "--credentials", "/etc/hostsim/credentials"};
static char file[512];

static void make(const char *issuer, const char *audience, const char *extra) {
    file[0] = '\0';
    strcat(file, "ACCESS_ISSUER=");
    strcat(file, issuer);
    strcat(file, "\nACCESS_AUDIENCE=");
    strcat(file, audience);
    strcat(file, "\n");
    strcat(file, extra);
}

static void check_refused(ctest_t *test, const char *text) {
    char line[160] = "clubd: ";
    CHECK(test, kit_ready(file));
    CHECK_EQ_I64(test, kit_run_serve(serve_words, 6), ROOT_EXIT_FAILED);
    strcat(line, text);
    CHECK(test, kit_said_error(line));
    CHECK_EQ_U64(test, hostsim_line_count(&clubd_kit_sim), 1);
    CHECK(test, !kit_data_has("events.raw"));
}

static void t_an_unknown_mode_is_refused(ctest_t *test) {
    make("https://sign-in.example.com", "0123456789abcdef", "ACCESS_MODE=maybe\n");
    check_refused(test, "ACCESS_MODE must be log or enforce");
}

static void t_an_issuer_without_https_is_refused(ctest_t *test) {
    make("http://sign-in.example.com", "0123456789abcdef", "");
    check_refused(test, "ACCESS_ISSUER must be https:// followed by a host name");
}

static void t_an_issuer_without_a_host_is_refused(ctest_t *test) {
    make("https://", "0123456789abcdef", "");
    check_refused(test, "ACCESS_ISSUER must be https:// followed by a host name");
}

static void t_an_overlong_audience_is_refused(ctest_t *test) {
    char audience[LONG_BYTES + 1];
    memset(audience, 'a', LONG_BYTES);
    audience[LONG_BYTES] = '\0';
    make("https://sign-in.example.com", audience, "");
    check_refused(test, "ACCESS_AUDIENCE must be 1 to 128 printable ASCII characters");
}

static void t_an_audience_with_a_space_is_refused(ctest_t *test) {
    make("https://sign-in.example.com", "two words", "");
    check_refused(test, "ACCESS_AUDIENCE must be 1 to 128 printable ASCII characters");
}

static void t_a_reader_with_a_space_is_refused(ctest_t *test) {
    make("https://sign-in.example.com", "0123456789abcdef", "ACCESS_READER_CLIENT_ID=two words\n");
    check_refused(test, "ACCESS_READER_CLIENT_ID must be 1 to 128 printable ASCII characters");
}

static void check_serves(ctest_t *test) {
    CHECK(test, kit_ready(file));
    CHECK_EQ_I64(test, kit_run_serve(serve_words, 6), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, kit_said("serving http://127.0.0.1:8080/mcp"), 1);
}

static void t_log_mode_starts(ctest_t *test) {
    make("https://sign-in.example.com", "0123456789abcdef", "ACCESS_MODE=log\n");
    check_serves(test);
}

static void t_an_unset_mode_starts(ctest_t *test) {
    make("https://sign-in.example.com", "0123456789abcdef", "");
    check_serves(test);
}

CTEST_SUITE("clubd_access",
            {"an_unknown_mode_is_refused", t_an_unknown_mode_is_refused},
            {"an_issuer_without_https_is_refused", t_an_issuer_without_https_is_refused},
            {"an_issuer_without_a_host_is_refused", t_an_issuer_without_a_host_is_refused},
            {"an_overlong_audience_is_refused", t_an_overlong_audience_is_refused},
            {"an_audience_with_a_space_is_refused", t_an_audience_with_a_space_is_refused},
            {"a_reader_with_a_space_is_refused", t_a_reader_with_a_space_is_refused},
            {"log_mode_starts", t_log_mode_starts},
            {"an_unset_mode_starts", t_an_unset_mode_starts})
