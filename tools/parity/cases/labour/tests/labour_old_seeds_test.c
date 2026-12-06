#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/labour/case_prep_busy.h"
#include "tools/parity/cases/labour/case_prep_scene.h"
#include "tools/parity/cases/labour/lbcase_facts.h"
#include "tools/parity/cases/labour/lbcase_old.h"

enum { LOG_ROOM = 2097152 };

static lbcase_old_work work;
static unsigned char first_room[LOG_ROOM];
static unsigned char second_room[LOG_ROOM];

static bool log_of_old(unsigned char *room, size_t *length) {
    return golden_old_read_log(&work.golden, room, LOG_ROOM, length) == GOLDEN_OLD_OK;
}

static bool facts_on_old(const unsigned char *log, size_t length, lbcase_facts_kind kind) {
    core_str_t name = core_str_from_cstr("club.dlog");
    ports_kfs_t files = simfs_port(&work.golden.files);
    return simfs_init(&work.golden.files, work.golden.storage, sizeof work.golden.storage, GOLDEN_OLD_FILES, GOLDEN_OLD_DATA_BYTES) &&
           files.ops->replace(files.ctx, name, log, length, 0600) == PORTS_KFS_OK && lbcase_facts_append(files, name, kind);
}

static bool calendar_seed(unsigned char *room, size_t *length, lbcase_facts_kind kind) {
    core_str_t typical;
    return lbcase_seed_log(LBCASE_TYPICAL, &typical) && facts_on_old((const unsigned char *)typical.ptr, typical.len, kind) &&
           log_of_old(room, length);
}

static bool prepared(core_str_t seed, core_str_t prep, unsigned char *room, size_t *count) {
    return lbcase_old_run_log(&work, seed, prep) == LBCASE_OLD_OK && log_of_old(room, count);
}

static void check_seed(ctest_t *test, lbcase_seed seed, lbcase_facts_kind kind, core_str_t prep) {
    core_str_t stored;
    size_t length = 0;
    size_t count = 0;
    CHECK(test, lbcase_seed_log(seed, &stored));
    CHECK(test, calendar_seed(first_room, &length, kind));
    CHECK(test, prepared((core_str_t){(const char *)first_room, length}, prep, second_room, &count));
    CHECK_EQ_U64(test, count, stored.len);
    CHECK(test, memcmp(second_room, stored.ptr, count < stored.len ? count : stored.len) == 0);
}

static void t_the_scene_seed_is_the_prep_case_run_on_the_calendar_facts(ctest_t *test) {
    check_seed(test, LBCASE_SCENE, LBCASE_FACTS_SCENE, (core_str_t){(const char *)lbcase_case_prep_scene, lbcase_case_prep_scene_len});
}

static void t_the_busy_seed_is_the_prep_case_run_on_the_busy_nights(ctest_t *test) {
    check_seed(test, LBCASE_BUSY, LBCASE_FACTS_BUSY, (core_str_t){(const char *)lbcase_case_prep_busy, lbcase_case_prep_busy_len});
}

static void t_every_base_dump_is_the_old_dump_of_its_seed(ctest_t *test) {
    core_str_t log;
    core_str_t base;
    for (int seed = LBCASE_EMPTY; seed <= LBCASE_BUSY; seed++) {
        CHECK_EQ_I64(test, golden_old_make_log(&work.golden, GOLDEN_OLD_EMPTY), GOLDEN_OLD_OK);
        if (lbcase_seed_log((lbcase_seed)seed, &log)) {
            CHECK_EQ_I64(test, golden_old_replace_log(&work.golden, (const unsigned char *)log.ptr, log.len), GOLDEN_OLD_OK);
        }
        work.golden.families = DUMP_OLD_VENUE;
        CHECK_EQ_I64(test, golden_old_dump(&work.golden), GOLDEN_OLD_OK);
        CHECK(test, lbcase_seed_base((lbcase_seed)seed, &base));
        CHECK_EQ_U64(test, work.golden.length, base.len);
        CHECK(test, memcmp(work.golden.text, base.ptr, base.len) == 0);
    }
}

CTEST_SUITE("labour_old_seeds",
            {"the_scene_seed_is_the_prep_case_run_on_the_calendar_facts", t_the_scene_seed_is_the_prep_case_run_on_the_calendar_facts},
            {"the_busy_seed_is_the_prep_case_run_on_the_busy_nights", t_the_busy_seed_is_the_prep_case_run_on_the_busy_nights},
            {"every_base_dump_is_the_old_dump_of_its_seed", t_every_base_dump_is_the_old_dump_of_its_seed})
