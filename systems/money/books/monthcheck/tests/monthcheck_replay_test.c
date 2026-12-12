#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

static monthcheck_list first_list;
static monthcheck_list second_list;
static world_states kept;
static books_month_figures figures;

static bool busy_world(void) {
    world_use(WORLD_FIRST);
    return world_clean_month() && world_account("2026-10-01", NULL) == 2 &&
           world_device(BOOKS_REGISTER_DOOR, BOOKS_MIRROR_POS, "2026-01-01") == 2 &&
           monthcheck_world_cash("2026-11-26", LEDGER_SHARED_OUT, 450) == 3 &&
           world_close("2026-10-01", world_utc("2026-11-09", WORLD_NOON)) &&
           monthcheck_world_cash("2026-10-20", LEDGER_SHARED_IN, 700) == 4 &&
           world_shift(&(world_shift_spec){.night = "2026-11-21", .slot = 1, .person = WORLD_PERSON, .pay = 4500});
}

static world_states *world_at(uint32_t index) {
    world_use(index);
    return world_now();
}

static bool same_states(void) {
    world_states *first = world_at(WORLD_FIRST);
    world_states *second = world_at(WORLD_SECOND);
    world_use(WORLD_FIRST);
    return memcmp(&first->mine, &second->mine, sizeof first->mine) == 0 &&
           memcmp(&first->recon, &second->recon, sizeof first->recon) == 0 &&
           memcmp(&first->fiscal, &second->fiscal, sizeof first->fiscal) == 0 &&
           memcmp(&first->ledger, &second->ledger, sizeof first->ledger) == 0 &&
           memcmp(&first->sales, &second->sales, sizeof first->sales) == 0 &&
           memcmp(&first->venue, &second->venue, sizeof first->venue) == 0;
}

static bool check_in(uint32_t index, const char *month, const char *today, monthcheck_list *list) {
    bool checked;
    world_use(index);
    checked = world_check(month, today, list);
    world_use(WORLD_FIRST);
    return checked;
}

static bool same_check(const char *month, const char *today) {
    return check_in(WORLD_FIRST, month, today, &first_list) && check_in(WORLD_SECOND, month, today, &second_list) &&
           memcmp(&first_list, &second_list, sizeof first_list) == 0;
}

static bool same_figures(const char *month) {
    books_month_figures first;
    books_month_figures second;
    bool both;
    world_use(WORLD_FIRST);
    both = world_figures(month, &first);
    world_use(WORLD_SECOND);
    both = world_figures(month, &second) && both;
    world_use(WORLD_FIRST);
    return both && memcmp(&first, &second, sizeof first) == 0;
}

static void t_a_replayed_log_gives_the_same_checklist_and_figures(ctest_t *test) {
    CHECK(test, busy_world());
    world_replay();
    CHECK(test, same_states());
    CHECK(test, same_check("2026-11-01", "2026-12-08"));
    CHECK(test, same_check("2026-10-01", "2026-12-08"));
    CHECK(test, same_check("2026-11-01", "2026-12-02"));
    CHECK(test, same_figures("2026-11-01"));
    CHECK(test, same_figures("2026-10-01"));
    CHECK(test, check_in(WORLD_FIRST, "2026-10-01", "2026-12-08", &first_list));
    CHECK_EQ_U64(test, first_list.changed, 1);
}

static bool same_tick(int32_t second_of_day) {
    world_raise first;
    world_raise second;
    uint32_t first_count;
    uint32_t second_count;
    world_use(WORLD_FIRST);
    first_count = world_tick(world_utc("2026-12-11", second_of_day), &first);
    world_use(WORLD_SECOND);
    second_count = world_tick(world_utc("2026-12-11", second_of_day), &second);
    world_use(WORLD_FIRST);
    return first_count == second_count && memcmp(&first, &second, sizeof first) == 0;
}

static void t_the_same_ticks_raise_the_same_notifications(ctest_t *test) {
    CHECK(test, busy_world());
    world_replay();
    for (int32_t step = 0; step < 8; step++) CHECK(test, same_tick(WORLD_NOON + step));
    CHECK_EQ_U64(test, world_at(WORLD_FIRST)->opened, 4);
    CHECK(test, memcmp(&world_at(WORLD_FIRST)->mine.raises, &world_at(WORLD_SECOND)->mine.raises,
                       sizeof kept.mine.raises) == 0);
    world_use(WORLD_FIRST);
}

static void t_the_checklist_does_not_change_its_inputs(ctest_t *test) {
    CHECK(test, busy_world());
    memcpy(&kept, world_now(), sizeof kept);
    CHECK(test, check_in(WORLD_FIRST, "2026-11-01", "2026-12-08", &first_list));
    CHECK(test, check_in(WORLD_FIRST, "2026-11-01", "2026-12-08", &second_list));
    CHECK(test, memcmp(&first_list, &second_list, sizeof first_list) == 0);
    CHECK(test, world_figures("2026-11-01", &figures));
    CHECK(test, memcmp(&kept, world_now(), sizeof kept) == 0);
}

CTEST_SUITE("monthcheck_replay",
            {"a_replayed_log_gives_the_same_checklist_and_figures",
             t_a_replayed_log_gives_the_same_checklist_and_figures},
            {"the_same_ticks_raise_the_same_notifications", t_the_same_ticks_raise_the_same_notifications},
            {"the_checklist_does_not_change_its_inputs", t_the_checklist_does_not_change_its_inputs})
