#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/monthend/mecase_facts.h"
#include "tools/parity/cases/monthend/mecase_old.h"

enum { LOG_ROOM = 2097152 };

static mecase_old_work work;
static unsigned char log_room[LOG_ROOM];

static bool facts_on_typical(size_t *length) {
    core_str_t typical;
    core_str_t name = core_str_from_cstr("club.dlog");
    ports_kfs_t files = simfs_port(&work.golden.files);
    return mecase_seed_log(MECASE_TYPICAL, &typical) &&
           simfs_init(&work.golden.files, work.golden.storage, sizeof work.golden.storage, GOLDEN_OLD_FILES, GOLDEN_OLD_DATA_BYTES) &&
           files.ops->replace(files.ctx, name, (const unsigned char *)typical.ptr, typical.len, 0600) == PORTS_KFS_OK &&
           mecase_facts_append(files, name) && golden_old_read_log(&work.golden, log_room, LOG_ROOM, length) == GOLDEN_OLD_OK;
}

static void check_stored(ctest_t *test) {
    core_str_t stored;
    size_t length = 0;
    CHECK(test, mecase_seed_log(MECASE_LEDGER, &stored));
    CHECK(test, facts_on_typical(&length));
    CHECK_EQ_U64(test, length, stored.len);
    CHECK(test, memcmp(log_room, stored.ptr, length < stored.len ? length : stored.len) == 0);
}

static void t_the_ledger_seed_is_the_typical_seed_with_the_ledger_facts(ctest_t *test) {
    check_stored(test);
}

static void t_the_ledger_seed_holds_twenty_nine_facts_after_the_typical_log(ctest_t *test) {
    core_str_t typical;
    core_str_t stored;
    CHECK(test, mecase_seed_log(MECASE_TYPICAL, &typical));
    CHECK(test, mecase_seed_log(MECASE_LEDGER, &stored));
    CHECK_EQ_U64(test, mecase_facts_count(), 29);
    CHECK_EQ_U64(test, (stored.len - typical.len) / 104, 29);
}

static void t_every_base_dump_is_the_old_dump_of_its_seed(ctest_t *test) {
    core_str_t log;
    core_str_t base;
    for (int seed = MECASE_EMPTY; seed <= MECASE_LEDGER; seed++) {
        CHECK_EQ_I64(test, golden_old_make_log(&work.golden, GOLDEN_OLD_EMPTY), GOLDEN_OLD_OK);
        if (mecase_seed_log((mecase_seed)seed, &log)) {
            CHECK_EQ_I64(test, golden_old_replace_log(&work.golden, (const unsigned char *)log.ptr, log.len), GOLDEN_OLD_OK);
        }
        work.golden.families = DUMP_OLD_VENUE | DUMP_OLD_NOTIFY | DUMP_OLD_MONEY;
        CHECK_EQ_I64(test, golden_old_dump(&work.golden), GOLDEN_OLD_OK);
        CHECK(test, mecase_seed_base((mecase_seed)seed, &base));
        CHECK_EQ_U64(test, work.golden.length, base.len);
        CHECK(test, memcmp(work.golden.text, base.ptr, base.len) == 0);
    }
}

CTEST_SUITE("monthend_old_seeds",
            {"the_ledger_seed_is_the_typical_seed_with_the_ledger_facts", t_the_ledger_seed_is_the_typical_seed_with_the_ledger_facts},
            {"the_ledger_seed_holds_twenty_nine_facts_after_the_typical_log", t_the_ledger_seed_holds_twenty_nine_facts_after_the_typical_log},
            {"every_base_dump_is_the_old_dump_of_its_seed", t_every_base_dump_is_the_old_dump_of_its_seed})
