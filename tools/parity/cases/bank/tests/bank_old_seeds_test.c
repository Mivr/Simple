#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/bank/bkcase_facts.h"
#include "tools/parity/cases/bank/bkcase_old.h"

enum { LOG_ROOM = 2097152 };

static bkcase_old_work work;
static unsigned char log_room[LOG_ROOM];

static bool facts_on_typical(bkcase_facts_kind kind, size_t *length) {
    core_str_t typical;
    core_str_t name = core_str_from_cstr("club.dlog");
    ports_kfs_t files = simfs_port(&work.golden.files);
    return bkcase_seed_log(BKCASE_TYPICAL, &typical) &&
           simfs_init(&work.golden.files, work.golden.storage, sizeof work.golden.storage, GOLDEN_OLD_FILES, GOLDEN_OLD_DATA_BYTES) &&
           files.ops->replace(files.ctx, name, (const unsigned char *)typical.ptr, typical.len, 0600) == PORTS_KFS_OK &&
           bkcase_facts_append(files, name, kind) && golden_old_read_log(&work.golden, log_room, LOG_ROOM, length) == GOLDEN_OLD_OK;
}

static void check_stored(ctest_t *test, bkcase_seed seed, bkcase_facts_kind kind) {
    core_str_t stored;
    size_t length = 0;
    CHECK(test, bkcase_seed_log(seed, &stored));
    CHECK(test, facts_on_typical(kind, &length));
    CHECK_EQ_U64(test, length, stored.len);
    CHECK(test, memcmp(log_room, stored.ptr, length < stored.len ? length : stored.len) == 0);
}

static void t_the_story_seed_is_the_typical_seed_with_the_story_facts(ctest_t *test) {
    check_stored(test, BKCASE_STORY, BKCASE_FACTS_STORY);
}

static void t_the_bare_seed_is_the_typical_seed_with_one_receipt(ctest_t *test) {
    check_stored(test, BKCASE_BARE, BKCASE_FACTS_BARE);
}

static void t_the_many_seed_is_the_typical_seed_with_a_full_list_of_payees(ctest_t *test) {
    check_stored(test, BKCASE_MANY, BKCASE_FACTS_MANY);
}

static void t_every_base_dump_is_the_old_dump_of_its_seed(ctest_t *test) {
    core_str_t log;
    core_str_t base;
    for (int seed = BKCASE_EMPTY; seed <= BKCASE_MANY; seed++) {
        CHECK_EQ_I64(test, golden_old_make_log(&work.golden, GOLDEN_OLD_EMPTY), GOLDEN_OLD_OK);
        if (bkcase_seed_log((bkcase_seed)seed, &log)) {
            CHECK_EQ_I64(test, golden_old_replace_log(&work.golden, (const unsigned char *)log.ptr, log.len), GOLDEN_OLD_OK);
        }
        work.golden.families = DUMP_OLD_VENUE | DUMP_OLD_MONEY;
        CHECK_EQ_I64(test, golden_old_dump(&work.golden), GOLDEN_OLD_OK);
        CHECK(test, bkcase_seed_base((bkcase_seed)seed, &base));
        CHECK_EQ_U64(test, work.golden.length, base.len);
        CHECK(test, memcmp(work.golden.text, base.ptr, base.len) == 0);
    }
}

CTEST_SUITE("bank_old_seeds",
            {"the_story_seed_is_the_typical_seed_with_the_story_facts", t_the_story_seed_is_the_typical_seed_with_the_story_facts},
            {"the_bare_seed_is_the_typical_seed_with_one_receipt", t_the_bare_seed_is_the_typical_seed_with_one_receipt},
            {"the_many_seed_is_the_typical_seed_with_a_full_list_of_payees", t_the_many_seed_is_the_typical_seed_with_a_full_list_of_payees},
            {"every_base_dump_is_the_old_dump_of_its_seed", t_every_base_dump_is_the_old_dump_of_its_seed})
