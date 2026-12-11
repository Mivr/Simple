#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/new/golden/golden_old.h"
#include "tools/dump/new/golden/money_dump.h"
#include "tools/dump/new/golden/notify_dump.h"
#include "tools/dump/new/golden/rich_dump.h"
#include "tools/dump/new/golden/seed_dump.h"
#include "tools/dump/new/golden/seed_log.h"
#include "tools/dump/new/golden/venue_dump.h"
#include "tools/dump/new/golden/viva_dump.h"

enum { LOG_ROOM_BYTES = 1048576 };

static golden_old_work work;
static unsigned char log_room[LOG_ROOM_BYTES];

static const char empty_dump[] =
    "calendar.counts events=0 series=0 rejected=0\n"
    "people.counts people=0 rejected=0\n"
    "reservations.counts records=0 last_change=0 dropped=0 rejected=0 waiting=0 failed=0 bookings_waiting=0 texts_refused=0\n"
    "sync.icash initial=1\n"
    "sync.d1 initial=1\n"
    "sync.access initial=1\n"
    "sync.viva initial=1\n";

static bool dump_is(const unsigned char *golden, size_t length) {
    return work.length == length && memcmp(work.text, golden, length) == 0;
}

static void t_the_seed_log_is_what_the_old_runner_writes(ctest_t *test) {
    size_t count = 0;
    CHECK_EQ_I64(test, golden_old_make_log(&work, GOLDEN_OLD_RAW_SEED), GOLDEN_OLD_OK);
    CHECK_EQ_I64(test, golden_old_read_log(&work, log_room, sizeof log_room, &count), GOLDEN_OLD_OK);
    CHECK_EQ_U64(test, count, golden_seed_log_len);
    CHECK(test, memcmp(log_room, golden_seed_log, golden_seed_log_len) == 0);
}

static void t_the_seed_dump_is_the_old_dump_of_the_seed_log(ctest_t *test) {
    CHECK_EQ_I64(test, golden_old_make_log(&work, GOLDEN_OLD_EMPTY), GOLDEN_OLD_OK);
    CHECK_EQ_I64(test, golden_old_replace_seed(&work, golden_seed_log, golden_seed_log_len), GOLDEN_OLD_OK);
    CHECK_EQ_I64(test, golden_old_dump(&work), GOLDEN_OLD_OK);
    CHECK_EQ_U64(test, work.length, golden_seed_dump_len);
    CHECK(test, dump_is(golden_seed_dump, golden_seed_dump_len));
}

static void t_the_rich_dump_is_the_old_dump_of_the_rich_log(ctest_t *test) {
    CHECK_EQ_I64(test, golden_old_make_log(&work, GOLDEN_OLD_RICH), GOLDEN_OLD_OK);
    CHECK_EQ_I64(test, golden_old_dump(&work), GOLDEN_OLD_OK);
    CHECK_EQ_U64(test, work.length, golden_rich_dump_len);
    CHECK(test, dump_is(golden_rich_dump, golden_rich_dump_len));
}

static void t_the_venue_dump_is_the_old_dump_of_the_venue_log(ctest_t *test) {
    CHECK_EQ_I64(test, golden_old_make_log(&work, GOLDEN_OLD_VENUE), GOLDEN_OLD_OK);
    CHECK_EQ_I64(test, golden_old_dump(&work), GOLDEN_OLD_OK);
    CHECK_EQ_U64(test, work.length, golden_venue_dump_len);
    CHECK(test, dump_is(golden_venue_dump, golden_venue_dump_len));
}

static void t_the_notify_dump_is_the_old_dump_of_the_notify_log(ctest_t *test) {
    CHECK_EQ_I64(test, golden_old_make_log(&work, GOLDEN_OLD_NOTIFY), GOLDEN_OLD_OK);
    CHECK_EQ_I64(test, golden_old_dump(&work), GOLDEN_OLD_OK);
    CHECK_EQ_U64(test, work.length, golden_notify_dump_len);
    CHECK(test, dump_is(golden_notify_dump, golden_notify_dump_len));
}

static void t_the_money_dump_is_the_old_dump_of_the_money_log(ctest_t *test) {
    CHECK_EQ_I64(test, golden_old_make_log(&work, GOLDEN_OLD_MONEY), GOLDEN_OLD_OK);
    CHECK_EQ_I64(test, golden_old_dump(&work), GOLDEN_OLD_OK);
    CHECK_EQ_U64(test, work.length, golden_money_dump_len);
    CHECK(test, dump_is(golden_money_dump, golden_money_dump_len));
}

static void t_the_viva_dump_is_the_old_dump_of_the_viva_log(ctest_t *test) {
    CHECK_EQ_I64(test, golden_old_make_log(&work, GOLDEN_OLD_VIVA), GOLDEN_OLD_OK);
    CHECK_EQ_I64(test, golden_old_dump(&work), GOLDEN_OLD_OK);
    CHECK_EQ_U64(test, work.length, golden_viva_dump_len);
    CHECK(test, dump_is(golden_viva_dump, golden_viva_dump_len));
}

static void t_the_dump_of_an_empty_log_is_the_literal_one(ctest_t *test) {
    CHECK_EQ_I64(test, golden_old_make_log(&work, GOLDEN_OLD_EMPTY), GOLDEN_OLD_OK);
    CHECK_EQ_I64(test, golden_old_dump(&work), GOLDEN_OLD_OK);
    CHECK_EQ_U64(test, work.length, strlen(empty_dump));
    CHECK(test, memcmp(work.text, empty_dump, work.length) == 0);
}

CTEST_SUITE("golden_old", {"the_seed_log_is_what_the_old_runner_writes", t_the_seed_log_is_what_the_old_runner_writes},
            {"the_seed_dump_is_the_old_dump_of_the_seed_log", t_the_seed_dump_is_the_old_dump_of_the_seed_log},
            {"the_rich_dump_is_the_old_dump_of_the_rich_log", t_the_rich_dump_is_the_old_dump_of_the_rich_log},
            {"the_venue_dump_is_the_old_dump_of_the_venue_log", t_the_venue_dump_is_the_old_dump_of_the_venue_log},
            {"the_notify_dump_is_the_old_dump_of_the_notify_log", t_the_notify_dump_is_the_old_dump_of_the_notify_log},
            {"the_money_dump_is_the_old_dump_of_the_money_log", t_the_money_dump_is_the_old_dump_of_the_money_log},
            {"the_viva_dump_is_the_old_dump_of_the_viva_log", t_the_viva_dump_is_the_old_dump_of_the_viva_log},
            {"the_dump_of_an_empty_log_is_the_literal_one", t_the_dump_of_an_empty_log_is_the_literal_one})
