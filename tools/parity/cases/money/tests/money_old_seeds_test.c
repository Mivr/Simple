#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/money/mocase_facts.h"
#include "tools/parity/cases/money/mocase_old.h"

enum { LOG_ROOM = 2097152 };

static mocase_old_work work;
static unsigned char log_room[LOG_ROOM];

static bool facts_on_typical(mocase_facts_kind kind, size_t *length) {
    core_str_t typical;
    core_str_t name = core_str_from_cstr("club.dlog");
    ports_kfs_t files = simfs_port(&work.golden.files);
    return mocase_seed_log(MOCASE_TYPICAL, &typical) &&
           simfs_init(&work.golden.files, work.golden.storage, sizeof work.golden.storage, GOLDEN_OLD_FILES, GOLDEN_OLD_DATA_BYTES) &&
           files.ops->replace(files.ctx, name, (const unsigned char *)typical.ptr, typical.len, 0600) == PORTS_KFS_OK &&
           mocase_facts_append(files, name, kind) && golden_old_read_log(&work.golden, log_room, LOG_ROOM, length) == GOLDEN_OLD_OK;
}

static void check_stored(ctest_t *test, mocase_seed seed, mocase_facts_kind kind) {
    core_str_t stored;
    size_t length = 0;
    CHECK(test, mocase_seed_log(seed, &stored));
    CHECK(test, facts_on_typical(kind, &length));
    CHECK_EQ_U64(test, length, stored.len);
    CHECK(test, memcmp(log_room, stored.ptr, length < stored.len ? length : stored.len) == 0);
}

static void t_the_week_seed_is_the_typical_seed_with_the_week_facts(ctest_t *test) {
    check_stored(test, MOCASE_WEEK, MOCASE_FACTS_WEEK);
}

static void t_the_running_seed_is_the_week_with_an_early_mark(ctest_t *test) {
    check_stored(test, MOCASE_RUNNING, MOCASE_FACTS_RUNNING);
}

static void t_the_unmarked_seed_is_the_week_without_a_mark(ctest_t *test) {
    check_stored(test, MOCASE_UNMARKED, MOCASE_FACTS_UNMARKED);
}

static void t_the_crowd_seed_is_the_typical_seed_with_sixty_two_busy_nights(ctest_t *test) {
    check_stored(test, MOCASE_CROWD, MOCASE_FACTS_CROWD);
}

static void t_the_fact_counts_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, mocase_facts_count(MOCASE_FACTS_WEEK), 328);
    CHECK_EQ_U64(test, mocase_facts_count(MOCASE_FACTS_RUNNING), 328);
    CHECK_EQ_U64(test, mocase_facts_count(MOCASE_FACTS_UNMARKED), 327);
    CHECK_EQ_U64(test, mocase_facts_count(MOCASE_FACTS_CROWD), 745);
}

static void t_every_base_dump_is_the_old_dump_of_its_seed(ctest_t *test) {
    core_str_t log;
    core_str_t base;
    for (int seed = MOCASE_EMPTY; seed <= MOCASE_CROWD; seed++) {
        CHECK_EQ_I64(test, golden_old_make_log(&work.golden, GOLDEN_OLD_EMPTY), GOLDEN_OLD_OK);
        if (mocase_seed_log((mocase_seed)seed, &log)) {
            CHECK_EQ_I64(test, golden_old_replace_log(&work.golden, (const unsigned char *)log.ptr, log.len), GOLDEN_OLD_OK);
        }
        work.golden.families = DUMP_OLD_VENUE | DUMP_OLD_NOTIFY | DUMP_OLD_MONEY;
        CHECK_EQ_I64(test, golden_old_dump(&work.golden), GOLDEN_OLD_OK);
        CHECK(test, mocase_seed_base((mocase_seed)seed, &base));
        CHECK_EQ_U64(test, work.golden.length, base.len);
        CHECK(test, memcmp(work.golden.text, base.ptr, base.len) == 0);
    }
}

CTEST_SUITE("money_old_seeds",
            {"the_week_seed_is_the_typical_seed_with_the_week_facts", t_the_week_seed_is_the_typical_seed_with_the_week_facts},
            {"the_running_seed_is_the_week_with_an_early_mark", t_the_running_seed_is_the_week_with_an_early_mark},
            {"the_unmarked_seed_is_the_week_without_a_mark", t_the_unmarked_seed_is_the_week_without_a_mark},
            {"the_crowd_seed_is_the_typical_seed_with_sixty_two_busy_nights", t_the_crowd_seed_is_the_typical_seed_with_sixty_two_busy_nights},
            {"the_fact_counts_are_pinned", t_the_fact_counts_are_pinned},
            {"every_base_dump_is_the_old_dump_of_its_seed", t_every_base_dump_is_the_old_dump_of_its_seed})
