#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/tests/kit.h"
#include "ctest/ctest.h"

enum { BIG_BYTES = 16385 };

static char big[BIG_BYTES + 1];
static char *const serve_words[] = {"--dir", "/srv/clubd", "--port", "8080", "--credentials", "/etc/hostsim/credentials"};
static const char ISSUER[] = "ACCESS_ISSUER=https://sign-in.example.com\n";
static const char AUDIENCE[] = "ACCESS_AUDIENCE=0123456789abcdef\n";

static void refused_with(ctest_t *test, const char *credentials, const char *text) {
    char line[256] = "clubd: ";
    CHECK(test, kit_ready(credentials));
    CHECK_EQ_I64(test, kit_run_serve(serve_words, 6), ROOT_EXIT_FAILED);
    strcat(line, text);
    CHECK(test, kit_said_error(line));
    CHECK_EQ_U64(test, hostsim_line_count(&clubd_kit_sim), 1);
    CHECK(test, !kit_data_has("events.raw"));
}

static void t_a_missing_credentials_file_is_refused(ctest_t *test) {
    static char *options[] = {"--dir", "/srv/clubd", "--port", "8080", "--credentials", "/etc/hostsim/absent"};
    CHECK(test, kit_ready(NULL));
    CHECK_EQ_I64(test, kit_run_serve(options, 6), ROOT_EXIT_FAILED);
    CHECK(test, kit_said_error("clubd: cannot read the credentials file"));
    CHECK(test, !kit_data_has("events.raw"));
}

static void t_a_credentials_path_without_a_name_is_refused(ctest_t *test) {
    static char *options[] = {"--dir", "/srv/clubd", "--port", "8080", "--credentials", "/etc/hostsim/"};
    CHECK(test, kit_ready(NULL));
    CHECK_EQ_I64(test, kit_run_serve(options, 6), ROOT_EXIT_FAILED);
    CHECK(test, kit_said_error("clubd: cannot read the credentials file"));
}

static bool no_secrets(void *context, uint8_t place, const char *path, ports_kfs_t *files) {
    (void)context;
    (void)path;
    (void)files;
    return place != ROOT_PLACE_CREDENTIALS;
}

static void t_a_missing_credentials_directory_is_refused(ctest_t *test) {
    CHECK(test, kit_ready(NULL));
    clubd_kit_sim.world.open = no_secrets;
    CHECK_EQ_I64(test, kit_run_serve(serve_words, 6), ROOT_EXIT_FAILED);
    CHECK(test, kit_said_error("clubd: cannot read the credentials file"));
    CHECK_EQ_U64(test, hostsim_line_count(&clubd_kit_sim), 1);
}

static void t_a_credentials_file_over_16384_bytes_is_refused(ctest_t *test) {
    memset(big, 'a', BIG_BYTES);
    memcpy(big, "ACCESS_MODE=", 12);
    refused_with(test, big, "the credentials file is larger than 16384 bytes");
}

static void t_an_invalid_credentials_line_is_named_with_its_number(ctest_t *test) {
    refused_with(test, "ACCESS_MODE=log\nnot a pair\n",
                 "the credentials file is invalid at line 2: the line is not KEY=VALUE with KEY of A-Z, 0-9 and _ starting with a letter");
}

static void t_a_repeated_key_is_named_and_its_value_is_not(ctest_t *test) {
    refused_with(test, "ACCESS_MODE=zzfakevalue\nACCESS_MODE=zzfakeother\n",
                 "the credentials file is invalid at line 2: the key ACCESS_MODE is given twice");
    CHECK_EQ_U64(test, kit_said("zzfake"), 0);
}

static void t_a_file_without_an_issuer_is_refused(ctest_t *test) {
    refused_with(test, AUDIENCE, "the credentials file lacks ACCESS_ISSUER");
}

static void t_serve_without_credentials_lacks_the_issuer(ctest_t *test) {
    static char *options[] = {"--dir", "/srv/clubd", "--port", "8080"};
    CHECK(test, kit_ready(NULL));
    CHECK_EQ_I64(test, kit_run_serve(options, 4), ROOT_EXIT_FAILED);
    CHECK(test, kit_said_error("clubd: the credentials file lacks ACCESS_ISSUER"));
    CHECK(test, !kit_data_has("events.raw"));
}

static void t_a_file_without_an_audience_is_refused(ctest_t *test) {
    refused_with(test, ISSUER, "the credentials file lacks ACCESS_AUDIENCE");
}

CTEST_SUITE("clubd_credentials",
            {"a_missing_credentials_file_is_refused", t_a_missing_credentials_file_is_refused},
            {"a_credentials_path_without_a_name_is_refused", t_a_credentials_path_without_a_name_is_refused},
            {"a_missing_credentials_directory_is_refused", t_a_missing_credentials_directory_is_refused},
            {"a_credentials_file_over_16384_bytes_is_refused", t_a_credentials_file_over_16384_bytes_is_refused},
            {"an_invalid_credentials_line_is_named_with_its_number", t_an_invalid_credentials_line_is_named_with_its_number},
            {"a_repeated_key_is_named_and_its_value_is_not", t_a_repeated_key_is_named_and_its_value_is_not},
            {"a_file_without_an_issuer_is_refused", t_a_file_without_an_issuer_is_refused},
            {"serve_without_credentials_lacks_the_issuer", t_serve_without_credentials_lacks_the_issuer},
            {"a_file_without_an_audience_is_refused", t_a_file_without_an_audience_is_refused})
