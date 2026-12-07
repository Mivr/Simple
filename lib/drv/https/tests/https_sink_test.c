#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"

enum { SAID_BYTES = 256 };

typedef struct said {
    uint32_t calls;
    bool error;
    char text[SAID_BYTES];
} said;

static said kept;

static void remember(void *context, bool error, core_str_t line) {
    said *target = context;
    target->calls++;
    target->error = error;
    if (line.len < sizeof target->text) memcpy(target->text, line.ptr, line.len);
}

static bool start_with_sink(https_sink sink) {
    https_config config;
    if (!https_fx_start()) return false;
    config = https_fx_config();
    config.sink = sink;
    return https_init(&fx_driver, &config);
}

static void t_the_operator_line_goes_through_the_sink(ctest_t *test) {
    fx_call call = fx_get("alpha.example", 1);
    memset(&kept, 0, sizeof kept);
    CHECK(test, start_with_sink((https_sink){.context = &kept, .say = remember}));
    CHECK(test, fx_take(STRAY_REQUEST, &call, false));
    CHECK_EQ_U64(test, kept.calls, 1);
    CHECK(test, kept.error);
    CHECK_EQ_STR(test, kept.text, "https: a request of system 0 kind 12288 was dropped: no kinds row names its subsystem");
}

static bool nothing_on_standard_error(void) {
    int ends[2];
    int saved = dup(STDERR_FILENO);
    char byte;
    fx_call call = fx_get("alpha.example", 2);
    if (saved < 0 || pipe(ends) != 0) return false;
    (void)fcntl(ends[0], F_SETFL, O_NONBLOCK);
    (void)dup2(ends[1], STDERR_FILENO);
    (void)fx_take(STRAY_REQUEST, &call, false);
    (void)dup2(saved, STDERR_FILENO);
    (void)close(saved);
    (void)close(ends[1]);
    byte = 0;
    ssize_t got = read(ends[0], &byte, 1);
    (void)close(ends[0]);
    return got <= 0;
}

static void t_a_null_sink_writes_nothing(ctest_t *test) {
    CHECK(test, start_with_sink((https_sink){0}));
    CHECK(test, nothing_on_standard_error());
    CHECK_EQ_U64(test, fx_driver.count, 0);
}

CTEST_SUITE("https_sink",
            {"the_operator_line_goes_through_the_sink", t_the_operator_line_goes_through_the_sink},
            {"a_null_sink_writes_nothing", t_a_null_sink_writes_nothing})
