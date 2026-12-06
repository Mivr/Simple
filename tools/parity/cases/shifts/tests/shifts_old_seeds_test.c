#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/shifts/case_prep_crew.h"
#include "tools/parity/cases/shifts/case_prep_gone.h"
#include "tools/parity/cases/shifts/case_prep_scene.h"
#include "tools/parity/cases/shifts/shcase_facts.h"
#include "tools/parity/cases/shifts/shcase_old.h"

enum { LOG_ROOM = 2097152 };

static shcase_old_work work;
static unsigned char first_room[LOG_ROOM];
static unsigned char second_room[LOG_ROOM];

static bool log_of_old(unsigned char *room, size_t *length) {
    return golden_old_read_log(&work.golden, room, LOG_ROOM, length) == GOLDEN_OLD_OK;
}

static bool facts_on_old(const unsigned char *log, size_t length, shcase_facts_kind kind) {
    core_str_t name = core_str_from_cstr("club.dlog");
    ports_kfs_t files = simfs_port(&work.golden.files);
    return simfs_init(&work.golden.files, work.golden.storage, sizeof work.golden.storage, GOLDEN_OLD_FILES, GOLDEN_OLD_DATA_BYTES) &&
           files.ops->replace(files.ctx, name, log, length, 0600) == PORTS_KFS_OK && shcase_facts_append(files, name, kind);
}

static bool calendar_seed(unsigned char *room, size_t *length) {
    core_str_t typical;
    return shcase_seed_log(SHCASE_TYPICAL, &typical) && facts_on_old((const unsigned char *)typical.ptr, typical.len, SHCASE_FACTS_CALENDAR) &&
           log_of_old(room, length);
}

static bool prepared(const unsigned char *log, size_t length, core_str_t prep, unsigned char *room, size_t *count) {
    core_str_t seed = {(const char *)log, length};
    return shcase_old_run_log(&work, seed, prep) == SHCASE_OLD_OK && log_of_old(room, count);
}

static void t_the_scene_seed_is_the_prep_case_run_on_the_calendar_facts(ctest_t *test) {
    core_str_t stored;
    size_t length = 0;
    size_t count = 0;
    core_str_t prep = {(const char *)shcase_case_prep_scene, shcase_case_prep_scene_len};
    CHECK(test, shcase_seed_log(SHCASE_SCENE, &stored));
    CHECK(test, calendar_seed(first_room, &length));
    CHECK(test, prepared(first_room, length, prep, second_room, &count));
    CHECK_EQ_U64(test, count, stored.len);
    CHECK(test, memcmp(second_room, stored.ptr, count < stored.len ? count : stored.len) == 0);
}

static void check_dropped(ctest_t *test, shcase_seed seed, core_str_t prep) {
    core_str_t scene;
    core_str_t stored;
    size_t length = 0;
    size_t count = 0;
    CHECK(test, shcase_seed_log(SHCASE_SCENE, &scene) && shcase_seed_log(seed, &stored));
    memcpy(first_room, scene.ptr, scene.len);
    CHECK(test, prepared(first_room, scene.len, prep, second_room, &length));
    CHECK(test, facts_on_old(second_room, length, SHCASE_FACTS_DROP_FRIDAY) && log_of_old(first_room, &count));
    CHECK_EQ_U64(test, count, stored.len);
    CHECK(test, memcmp(first_room, stored.ptr, count < stored.len ? count : stored.len) == 0);
}

static void t_the_orphan_seed_is_the_crew_with_the_first_friday_dropped(ctest_t *test) {
    check_dropped(test, SHCASE_ORPHAN, (core_str_t){(const char *)shcase_case_prep_crew, shcase_case_prep_crew_len});
}

static void t_the_gone_seed_is_a_started_friday_dropped_from_the_calendar(ctest_t *test) {
    check_dropped(test, SHCASE_GONE, (core_str_t){(const char *)shcase_case_prep_gone, shcase_case_prep_gone_len});
}

static void t_every_base_dump_is_the_old_dump_of_its_seed(ctest_t *test) {
    core_str_t log;
    core_str_t base;
    for (int seed = SHCASE_EMPTY; seed <= SHCASE_GONE; seed++) {
        CHECK_EQ_I64(test, golden_old_make_log(&work.golden, GOLDEN_OLD_EMPTY), GOLDEN_OLD_OK);
        if (shcase_seed_log((shcase_seed)seed, &log)) {
            CHECK_EQ_I64(test, golden_old_replace_log(&work.golden, (const unsigned char *)log.ptr, log.len), GOLDEN_OLD_OK);
        }
        work.golden.families = DUMP_OLD_VENUE;
        CHECK_EQ_I64(test, golden_old_dump(&work.golden), GOLDEN_OLD_OK);
        CHECK(test, shcase_seed_base((shcase_seed)seed, &base));
        CHECK_EQ_U64(test, work.golden.length, base.len);
        CHECK(test, memcmp(work.golden.text, base.ptr, base.len) == 0);
    }
}

CTEST_SUITE("shifts_old_seeds",
            {"the_scene_seed_is_the_prep_case_run_on_the_calendar_facts", t_the_scene_seed_is_the_prep_case_run_on_the_calendar_facts},
            {"the_orphan_seed_is_the_crew_with_the_first_friday_dropped", t_the_orphan_seed_is_the_crew_with_the_first_friday_dropped},
            {"the_gone_seed_is_a_started_friday_dropped_from_the_calendar", t_the_gone_seed_is_a_started_friday_dropped_from_the_calendar},
            {"every_base_dump_is_the_old_dump_of_its_seed", t_every_base_dump_is_the_old_dump_of_its_seed})
