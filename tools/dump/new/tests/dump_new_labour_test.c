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

static bool record_holds_pair(const char *record, const char *labour) {
    static char kind[32];
    static char subject[64];
    const char *space = strchr(labour + strlen("labour.raised "), ' ');
    size_t kind_bytes = (size_t)(space - (labour + strlen("labour.raised ")));
    memcpy(kind, labour + strlen("labour.raised "), kind_bytes);
    kind[kind_bytes] = ' ';
    kind[kind_bytes + 1u] = '\0';
    subject[0] = ' ';
    strcpy(subject + 1, space + 1);
    strcat(subject, " ");
    return strstr(record, kind) != NULL && strstr(record, subject) != NULL;
}

static bool notify_lists_pair(const char *labour) {
    for (size_t index = 0; index < dumpkit_new_count(); index++) {
        const char *line = dumpkit_new_line(index);
        if (strncmp(line, "notify.record ", 14) == 0 && record_holds_pair(line, labour)) return true;
    }
    return false;
}

static size_t labour_lines_in_notify(void) {
    size_t found = 0;
    for (size_t index = 0; index < dumpkit_new_count(); index++) {
        const char *line = dumpkit_new_line(index);
        if (strncmp(line, "notify.record ", 14) != 0) continue;
        if (strstr(line, " kind=1537 ") != NULL || strstr(line, " kind=1538 ") != NULL || strstr(line, " kind=1539 ") != NULL) found++;
    }
    return found;
}

static void t_labourwatchs_raised_set_is_derived_and_equals_notify_raised(ctest_t *test) {
    size_t raised = 0;
    CHECK(test, dumpkit_prepare_venue());
    dumpkit_set_families(DUMP_NEW_VENUE | DUMP_NEW_NOTIFY);
    CHECK_EQ_I64(test, dumpkit_dump_new(&(dump_new_report){0}), DUMP_NEW_OK);
    CHECK_EQ_U64(test, dumpkit_count_prefix("notify.record "), 4);
    for (size_t index = 0; index < dumpkit_derived_count(); index++) {
        if (strncmp(dumpkit_derived_line(index), "labour.raised ", 14) != 0) continue;
        CHECK(test, notify_lists_pair(dumpkit_derived_line(index)));
        raised++;
    }
    CHECK_EQ_U64(test, raised, 3);
    CHECK_EQ_U64(test, labour_lines_in_notify(), raised);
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
