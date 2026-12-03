#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/root/src/root_internal.h"

enum { PATH_BYTES = 512 };

static char data_dir[PATH_BYTES];
static char credentials[PATH_BYTES];
static char *words[8];

static const root_binding bindings[] = {{.system = 0, .kind = EV_SCOPE_KINDS, .driver = ROOT_DRIVER_CONSOLE}};
static const evhost_config hosting;

static void name_paths(const char *data, const char *secret) {
    const char *directory = getenv("TMPDIR");
    if (directory == NULL) directory = "/tmp";
    (void)snprintf(data_dir, sizeof data_dir, "%s/%s", directory, data);
    (void)snprintf(credentials, sizeof credentials, "%s/%s", directory, secret);
}

static int run_main(const root_config *config, int count) {
    static char program[] = "demo";
    static char serve[] = "serve";
    static char dir[] = "--dir";
    static char port[] = "--port";
    static char number[] = "8080";
    static char secret[] = "--credentials";
    char *given[] = {program, serve, dir, data_dir, port, number, secret, credentials};
    memcpy(words, given, sizeof given);
    return root_main(config, count, words);
}

static root_config config_of(const ev_application *application) {
    static evhost_config template;
    root_config config = {.host = &template, .program = "demo", .bindings = bindings, .binding_count = 1,
                          .keys_selector = "desk.keys", .endpoints_selector = "desk.table"};
    template = hosting;
    template.application = application;
    return config;
}

static const ev_system lone = {.name = "front"};
static const ev_system *const systems[] = {&lone};
static const ev_application application = {.name = "demo", .systems = systems, .system_count = 1};

static void t_bad_words_exit_2(ctest_t *test) {
    root_config config = config_of(&application);
    name_paths("unused", "unused");
    CHECK_EQ_I64(test, run_main(&config, 2), ROOT_EXIT_USAGE);
    words[1] = "run";
    CHECK_EQ_I64(test, root_main(&config, 6, words), ROOT_EXIT_USAGE);
}

static void t_an_invalid_configuration_exits_1(ctest_t *test) {
    root_config config = config_of(&application);
    name_paths("unused", "unused");
    config.program = NULL;
    CHECK_EQ_I64(test, run_main(&config, 6), ROOT_EXIT_FAILED);
    CHECK_EQ_I64(test, run_main(NULL, 6), ROOT_EXIT_FAILED);
    config = config_of(NULL);
    CHECK_EQ_I64(test, run_main(&config, 6), ROOT_EXIT_FAILED);
    config = config_of(&application);
    config.front = 1;
    CHECK_EQ_I64(test, run_main(&config, 6), ROOT_EXIT_FAILED);
}

static void t_missing_access_values_exit_1_and_make_no_directory(ctest_t *test) {
    root_config config = config_of(&application);
    name_paths("absent-data", "unused");
    CHECK_EQ_I64(test, run_main(&config, 6), ROOT_EXIT_FAILED);
    CHECK(test, access(data_dir, F_OK) != 0);
}

static void t_a_credentials_directory_is_never_made(ctest_t *test) {
    root_config config = config_of(&application);
    name_paths("absent-data", "absent-secrets/credentials");
    CHECK_EQ_I64(test, run_main(&config, 8), ROOT_EXIT_FAILED);
    name_paths("absent-data", "absent-secrets");
    CHECK(test, access(credentials, F_OK) != 0);
    CHECK(test, access(data_dir, F_OK) != 0);
}

CTEST_SUITE("root_main",
            {"bad_words_exit_2", t_bad_words_exit_2},
            {"an_invalid_configuration_exits_1", t_an_invalid_configuration_exits_1},
            {"missing_access_values_exit_1_and_make_no_directory", t_missing_access_values_exit_1_and_make_no_directory},
            {"a_credentials_directory_is_never_made", t_a_credentials_directory_is_never_made})
