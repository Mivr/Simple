#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/src/root_production.h"

static root_flock first;
static root_flock second;
static char key[ROOT_PATH_BYTES];

static core_str_t lock_key(const char *name) {
    const char *directory = getenv("TMPDIR");
    if (directory == NULL) directory = "/tmp";
    (void)snprintf(key, sizeof key, "%s/%s", directory, name);
    return core_str_from_cstr(key);
}

static void t_one_holder_at_a_time(ctest_t *test) {
    ports_lock_t one = root_flock_port(&first);
    ports_lock_t two = root_flock_port(&second);
    core_str_t name = lock_key("events.raw.lock");
    CHECK(test, !one.ops->held(one.ctx));
    CHECK_EQ_I64(test, one.ops->acquire(one.ctx, name, 1), PORTS_LOCK_OK);
    CHECK(test, one.ops->held(one.ctx));
    CHECK_EQ_I64(test, two.ops->acquire(two.ctx, name, 1), PORTS_LOCK_E_BUSY);
    CHECK(test, !two.ops->held(two.ctx));
    CHECK_EQ_I64(test, one.ops->acquire(one.ctx, name, 1), PORTS_LOCK_E_HELD);
    CHECK_EQ_I64(test, one.ops->release(one.ctx), PORTS_LOCK_OK);
    CHECK(test, !one.ops->held(one.ctx));
    CHECK_EQ_I64(test, two.ops->acquire(two.ctx, name, 1), PORTS_LOCK_OK);
    CHECK_EQ_I64(test, two.ops->release(two.ctx), PORTS_LOCK_OK);
}

static void t_odd_keys_and_releases_are_refused(ctest_t *test) {
    ports_lock_t one = root_flock_port(&first);
    static char overlong[ROOT_PATH_BYTES + 1];
    memset(overlong, 'k', sizeof overlong - 1u);
    CHECK_EQ_I64(test, one.ops->release(one.ctx), PORTS_LOCK_E_NOT_HELD);
    CHECK_EQ_I64(test, one.ops->acquire(one.ctx, (core_str_t){NULL, 0}, 1), PORTS_LOCK_E_ARG);
    CHECK_EQ_I64(test, one.ops->acquire(one.ctx, core_str_from_cstr(""), 1), PORTS_LOCK_E_ARG);
    CHECK_EQ_I64(test, one.ops->acquire(one.ctx, core_str_from_cstr(overlong), 1), PORTS_LOCK_E_ARG);
    CHECK_EQ_I64(test, one.ops->acquire(one.ctx, lock_key("absent/events.raw.lock"), 1), PORTS_LOCK_E_ERROR);
    CHECK(test, !one.ops->held(one.ctx));
}

CTEST_SUITE("root_lock",
            {"one_holder_at_a_time", t_one_holder_at_a_time},
            {"odd_keys_and_releases_are_refused", t_odd_keys_and_releases_are_refused})
