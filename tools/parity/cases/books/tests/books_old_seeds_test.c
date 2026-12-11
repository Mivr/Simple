#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/books/bocase_old.h"
#include "tools/parity/cases/books/script_story.h"

enum { LOG_ROOM = 4194304 };

static bocase_old_work work;
static unsigned char log_room[LOG_ROOM];

static void t_the_story_seed_is_the_old_log_after_the_story_script(ctest_t *test) {
    core_str_t stored;
    size_t length = 0;
    core_str_t script = {(const char *)bocase_script_story, bocase_script_story_len};
    CHECK(test, bocase_seed_log(BOCASE_STORY, &stored));
    CHECK_EQ_I64(test, bocase_old_run_text(&work, BOCASE_TYPICAL, script), BOCASE_OLD_OK);
    CHECK_EQ_I64(test, golden_old_read_log(&work.golden, log_room, LOG_ROOM, &length), GOLDEN_OLD_OK);
    CHECK_EQ_U64(test, length, stored.len);
    CHECK(test, memcmp(log_room, stored.ptr, length < stored.len ? length : stored.len) == 0);
}

static void t_every_base_dump_is_the_old_dump_of_its_seed(ctest_t *test) {
    core_str_t log;
    core_str_t base;
    for (int seed = BOCASE_EMPTY; seed <= BOCASE_STORY; seed++) {
        CHECK_EQ_I64(test, golden_old_make_log(&work.golden, GOLDEN_OLD_EMPTY), GOLDEN_OLD_OK);
        if (bocase_seed_log((bocase_seed)seed, &log)) {
            CHECK_EQ_I64(test, golden_old_replace_log(&work.golden, (const unsigned char *)log.ptr, log.len), GOLDEN_OLD_OK);
        }
        work.golden.families = DUMP_OLD_VENUE | DUMP_OLD_MONEY;
        CHECK_EQ_I64(test, golden_old_dump(&work.golden), GOLDEN_OLD_OK);
        CHECK(test, bocase_seed_base((bocase_seed)seed, &base));
        CHECK_EQ_U64(test, work.golden.length, base.len);
        CHECK(test, memcmp(work.golden.text, base.ptr, base.len) == 0);
    }
}

CTEST_SUITE("books_old_seeds",
            {"the_story_seed_is_the_old_log_after_the_story_script", t_the_story_seed_is_the_old_log_after_the_story_script},
            {"every_base_dump_is_the_old_dump_of_its_seed", t_every_base_dump_is_the_old_dump_of_its_seed})
