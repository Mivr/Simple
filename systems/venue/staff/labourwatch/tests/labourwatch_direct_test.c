#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_fuzz.h"

enum { ORDER = 5 };

static uint64_t next_seq;

static bool tick_matches_model(int64_t now_s, model_raise *expected) {
    model_world world = {direct_book(), direct_roster(), direct_calendar(), direct_money(), direct_raises(),
                         direct_instance()->view.system};
    clock_tick tick = {.missed = 0, .reserved = 0};
    notify_raise raise;
    ev_head head;
    const unsigned char *payload = NULL;
    *expected = model_tick(&world, labourwatch_bench_us(now_s));
    if (!labourwatch_direct_handle(STAFF_CLOCK_TICK, &tick, sizeof tick, labourwatch_bench_us(now_s)) || !labourwatch_direct_sound()) return false;
    if (labourwatch_direct_total() != (expected->raised ? 1u : 0u)) return false;
    if (!expected->raised) return true;
    if (!direct_output(DIRECT_RAISE_SLOT, 0, &head, &payload)) return false;
    memcpy(&raise, payload, sizeof raise);
    if (raise.kind != expected->kind || memcmp(raise.subject, expected->subject, NOTIFY_SUBJECT_BYTES) != 0) return false;
    return raise.title_bytes == expected->title_bytes &&
           memcmp(payload + sizeof raise, expected->title, expected->title_bytes) == 0;
}

static bool fold_answer(uint16_t slot_offset, const model_raise *raised) {
    notify_opened opened = {.kind = raised->kind, .title_bytes = 0};
    memcpy(opened.subject, raised->subject, NOTIFY_SUBJECT_BYTES);
    return direct_fold_seq((uint16_t)(DIRECT_RAISE_SLOT + slot_offset), &opened, sizeof opened, ++next_seq);
}

static bool raised_as(const model_raise *expected, uint16_t kind, const char *title) {
    return expected->raised && expected->kind == kind &&
           labourwatch_bench_is((core_str_t){expected->title, expected->title_bytes}, title);
}

static bool step_in_order(uint16_t kind, const char *title) {
    model_raise expected;
    if (!tick_matches_model(bench_noon("2026-11-25"), &expected) || !raised_as(&expected, kind, title)) return false;
    return fold_answer(0, &expected) && fold_answer(1, &expected);
}

static bool raised_and_opened(int64_t now_s, uint16_t kind) {
    model_raise expected;
    if (!tick_matches_model(now_s, &expected) || !expected.raised || expected.kind != kind) return false;
    return fold_answer(1, &expected);
}

static void t_the_fuzz_world_raises_in_the_old_order(ctest_t *test) {
    static const uint16_t kinds[ORDER] = {NOTIFY_KIND_LABOUR_FINDING, NOTIFY_KIND_LABOUR_FINDING,
                                          NOTIFY_KIND_SCHEDULE_UNAPPROVED, NOTIFY_KIND_COVERAGE, NOTIFY_KIND_COVERAGE};
    static const char *const titles[ORDER] = {"Labour rule 2 2026-11-15", "Labour rule 2 2026-11-21",
                                              "Schedule 2026-12 not approved", "Staffing 2026-11-12",
                                              "Staffing 2026-11-19"};
    model_raise expected;
    CHECK(test, fuzz_world_build());
    for (uint32_t step = 0; step < ORDER; step++) CHECK(test, step_in_order(kinds[step], titles[step]));
    CHECK(test, tick_matches_model(bench_noon("2026-11-25"), &expected));
    CHECK(test, !expected.raised);
    CHECK_EQ_U64(test, labourwatch_raised_count(direct_raises()), ORDER);
}

static void t_an_approved_month_is_not_asked_for_in_the_fuzz_world(ctest_t *test) {
    model_raise expected;
    CHECK(test, fuzz_world_build());
    CHECK(test, raised_and_opened(bench_noon("2026-12-26"), NOTIFY_KIND_LABOUR_FINDING));
    CHECK(test, raised_and_opened(bench_noon("2026-12-26"), NOTIFY_KIND_COVERAGE));
    CHECK(test, tick_matches_model(bench_noon("2026-12-26"), &expected));
    CHECK(test, !expected.raised);
}

CTEST_SUITE("labourwatch_direct",
            {"the_fuzz_world_raises_in_the_old_order", t_the_fuzz_world_raises_in_the_old_order},
            {"an_approved_month_is_not_asked_for_in_the_fuzz_world",
             t_an_approved_month_is_not_asked_for_in_the_fuzz_world})
