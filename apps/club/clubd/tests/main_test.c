#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "apps/club/clubd/clubd_root.h"
#include "ctest/ctest.h"
#include "lib/drv/root/src/root_internal.h"

enum { PATH_BYTES = 512 };

static char data_dir[PATH_BYTES];
static char credentials[PATH_BYTES];

static void name_paths(void) {
    const char *directory = getenv("TMPDIR");
    if (directory == NULL) directory = "/tmp";
    (void)snprintf(data_dir, sizeof data_dir, "%s/clubd-absent-data", directory);
    (void)snprintf(credentials, sizeof credentials, "%s/clubd-absent-secrets/credentials", directory);
}

static void t_the_binary_exits_2_on_a_bad_command(ctest_t *test) {
    static char program[] = "clubd";
    static char import[] = "import";
    static char *words[] = {program, import};
    CHECK_EQ_I64(test, root_main(&clubd_root_config, 2, words), ROOT_EXIT_USAGE);
}

static void t_the_binary_never_makes_the_directories_it_cannot_read(ctest_t *test) {
    static char program[] = "clubd";
    static char serve[] = "serve";
    static char dir[] = "--dir";
    static char port[] = "--port";
    static char number[] = "8080";
    static char secret[] = "--credentials";
    char *words[] = {program, serve, dir, data_dir, port, number, secret, credentials};
    name_paths();
    CHECK_EQ_I64(test, root_main(&clubd_root_config, 8, words), ROOT_EXIT_FAILED);
    CHECK(test, access(data_dir, F_OK) != 0);
    CHECK(test, access(credentials, F_OK) != 0);
}

CTEST_SUITE("clubd_main",
            {"the_binary_exits_2_on_a_bad_command", t_the_binary_exits_2_on_a_bad_command},
            {"the_binary_never_makes_the_directories_it_cannot_read", t_the_binary_never_makes_the_directories_it_cannot_read})
