#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/parity/new/src/new_internal.h"

enum { STORAGE = 1048576, FILES = 4, DISK = 524288 };

static parity_new_runner runner;
static _Alignas(16) unsigned char storage[STORAGE];
static simfs_t place;

static parity_outside_call call_of(const char *operation, const char *body) {
    parity_outside_call call;
    memset(&call, 0, sizeof call);
    call.request.method = core_str_from_cstr("POST");
    call.request.host = core_str_from_cstr("v5.icash.bg");
    call.request.path = core_str_from_cstr("/clientapi/v1/login");
    call.request.body = core_str_from_cstr(body);
    call.route.service = "icash";
    call.route.length = strlen(operation);
    memcpy(call.route.operation, operation, call.route.length);
    return call;
}

static bool watching(void) {
    if (!simfs_init(&place, storage, sizeof storage, FILES, DISK)) return false;
    parity_new_prepare(&runner, simfs_port(&place), (parity_new_bodies){NULL, NULL});
    return parity_new_crash_place(&runner, &place) && parity_new_crash_watch(&runner, "icash", core_str_from_cstr("login"));
}

static void t_a_request_sent_again_byte_for_byte_is_a_repeat(ctest_t *test) {
    parity_outside_call first = call_of("login", "nonce=1");
    parity_outside_call other = call_of("login", "nonce=2");
    CHECK(test, watching());
    new_crash_served(&runner, &first);
    new_crash_served(&runner, &other);
    CHECK_EQ_U64(test, runner.crash.repeats, 0);
    new_crash_served(&runner, &first);
    CHECK_EQ_U64(test, runner.crash.repeats, 1);
    CHECK_EQ_U64(test, runner.crash.watched_repeats, 1);
    CHECK_EQ_U64(test, runner.crash.served, 3);
    CHECK_EQ_U64(test, runner.crash.served_at, simfs_steps(&place));
}

static void t_only_the_watched_operation_is_counted(ctest_t *test) {
    parity_outside_call listing = call_of("get-sale-items", "nonce=1");
    parity_outside_call elsewhere = call_of("login", "nonce=3");
    elsewhere.route.service = "d1";
    CHECK(test, watching());
    new_crash_served(&runner, &listing);
    new_crash_served(&runner, &elsewhere);
    CHECK_EQ_U64(test, runner.crash.served, 0);
    CHECK_EQ_U64(test, runner.crash.repeats, 0);
    new_crash_served(&runner, &listing);
    CHECK_EQ_U64(test, runner.crash.repeats, 1);
    CHECK_EQ_U64(test, runner.crash.watched_repeats, 0);
}

static void t_the_hook_refuses_what_it_cannot_use(ctest_t *test) {
    char long_name[PARITY_OUTSIDE_OPERATION_BYTES + 1];
    memset(long_name, 'a', sizeof long_name);
    CHECK(test, watching());
    CHECK(test, !parity_new_crash_arm(&runner, 0));
    CHECK(test, parity_new_crash_arm(&runner, 1));
    CHECK(test, !parity_new_crash_place(&runner, NULL));
    CHECK(test, !parity_new_crash_watch(&runner, "icash", (core_str_t){long_name, sizeof long_name}));
    CHECK(test, !parity_new_crash_watch(&runner, NULL, core_str_from_cstr("login")));
    parity_new_prepare(&runner, simfs_port(&place), (parity_new_bodies){NULL, NULL});
    CHECK(test, !parity_new_crash_arm(&runner, 1));
}

CTEST_SUITE("new_crash", {"a_request_sent_again_byte_for_byte_is_a_repeat", t_a_request_sent_again_byte_for_byte_is_a_repeat},
            {"only_the_watched_operation_is_counted", t_only_the_watched_operation_is_counted},
            {"the_hook_refuses_what_it_cannot_use", t_the_hook_refuses_what_it_cannot_use})
