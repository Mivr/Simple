#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/alerts/alerts.h"
#include "systems/venue/staff/labourwatch/labourwatch.h"
#include "tools/dump/new/tests/dumpkit.h"

static const void *state_of(const char *selector, uint32_t bytes) {
    const evreplay *replay = dumpkit_replay();
    for (uint16_t system = 0; system < evplan_system_count(&replay->plan); system++) {
        uint16_t index = evreplay_selector(replay, system, selector);
        uint32_t found = 0;
        const void *state;
        if (index == EVPLAN_NONE) continue;
        state = evreplay_state(replay, system, index, &found);
        return found == bytes ? state : NULL;
    }
    return NULL;
}

static bool dumped(void) {
    dump_new_report report;
    return dumpkit_prepare_venue() && dumpkit_dump_new(&report) == DUMP_NEW_OK;
}

static uint32_t labour_records(const alerts_list *list) {
    uint32_t found = 0;
    for (uint32_t number = 1; number <= alerts_count(list); number++) {
        const alerts_record *record = alerts_get(list, number);
        if (record != NULL && labourwatch_labour_kind(record->kind)) found++;
    }
    return found;
}

static bool notify_holds_every_raised_pair(const labourwatch_raises *raises, const alerts_list *list) {
    for (uint32_t index = 0; index < labourwatch_raised_count(raises); index++) {
        if (!alerts_raised(list, raises->raised[index].kind, raises->raised[index].subject)) return false;
    }
    return true;
}

static bool the_set_holds_every_labour_record(const labourwatch_raises *raises, const alerts_list *list) {
    for (uint32_t number = 1; number <= alerts_count(list); number++) {
        const alerts_record *record = alerts_get(list, number);
        if (record == NULL) return false;
        if (labourwatch_labour_kind(record->kind) != labourwatch_raised(raises, record->kind, record->subject)) return false;
    }
    return true;
}

static void t_labourwatchs_raised_set_is_derived_and_equals_notify_raised(ctest_t *test) {
    const labourwatch_raises *raises;
    const alerts_list *list;
    CHECK(test, dumped());
    raises = state_of("staff.labourwatch_raises", sizeof(labourwatch_raises));
    list = state_of("notify.list", sizeof(alerts_list));
    CHECK(test, raises != NULL && list != NULL);
    CHECK_EQ_U64(test, alerts_count(list), 4);
    CHECK_EQ_U64(test, labourwatch_raised_count(raises), labour_records(list));
    CHECK(test, notify_holds_every_raised_pair(raises, list));
    CHECK(test, the_set_holds_every_labour_record(raises, list));
}

static void t_the_derived_lines_list_the_set_in_order(ctest_t *test) {
    CHECK(test, dumped());
    CHECK_EQ_U64(test, dumpkit_derived_count(), 5);
    CHECK_EQ_STR(test, dumpkit_derived_line(0), "labour.raised kind=1537 subject=03000000305100000500000000000000");
    CHECK_EQ_STR(test, dumpkit_derived_line(1), "labour.raised kind=1538 subject=53510000000000000000000000000000");
    CHECK_EQ_STR(test, dumpkit_derived_line(2), "labour.raised kind=1539 subject=33510000000000000000000000000000");
    CHECK_EQ_STR(test, dumpkit_derived_line(3), "labour.counts raised=3 pending=0 raised_full=0 pending_full=0 ignored=0");
    CHECK_EQ_STR(test, dumpkit_derived_line(4), "money.venue_counts nights=0 devices=0 rejected=0");
}

static void t_a_pair_neither_side_holds_is_in_neither(ctest_t *test) {
    const labourwatch_raises *raises;
    const alerts_list *list;
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    CHECK(test, dumped());
    raises = state_of("staff.labourwatch_raises", sizeof(labourwatch_raises));
    list = state_of("notify.list", sizeof(alerts_list));
    CHECK(test, raises != NULL && list != NULL);
    labourwatch_day_subject(20900, subject);
    CHECK(test, !labourwatch_raised(raises, NOTIFY_KIND_SCHEDULE_UNAPPROVED, subject));
    CHECK(test, !alerts_raised(list, NOTIFY_KIND_SCHEDULE_UNAPPROVED, subject));
    CHECK(test, alerts_raised(list, NOTIFY_KIND_PAYMENT_OVERDUE, (const uint8_t[NOTIFY_SUBJECT_BYTES]){1}));
    CHECK(test, !labourwatch_raised(raises, NOTIFY_KIND_PAYMENT_OVERDUE, (const uint8_t[NOTIFY_SUBJECT_BYTES]){1}));
}

CTEST_SUITE("dump_new_labour",
            {"labourwatchs_raised_set_is_derived_and_equals_notify_raised",
             t_labourwatchs_raised_set_is_derived_and_equals_notify_raised},
            {"the_derived_lines_list_the_set_in_order", t_the_derived_lines_list_the_set_in_order},
            {"a_pair_neither_side_holds_is_in_neither", t_a_pair_neither_side_holds_is_in_neither})
