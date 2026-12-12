#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/demo/app/demo_app.h"
#include "ctest/ctest.h"
#include "tools/dump/new/golden/money_dump.h"
#include "tools/dump/new/golden/notify_dump.h"
#include "tools/dump/new/golden/rich_dump.h"
#include "tools/dump/new/golden/seed_dump.h"
#include "tools/dump/new/golden/venue_dump.h"
#include "tools/dump/new/tests/dumpkit.h"

enum {
    COMPARED_IN_CLUB = 19,
    DERIVED_IN_CLUB = 11,
    STARTING_IN_CLUB = 61,
    NOT_COMPARED_IN_CLUB = 0,
    SELECTORS_IN_CLUB = 91,
    VENUE_SELECTORS = 24,
    FRONT_SELECTORS = 12,
    MONEY_SELECTORS = 32,
    OUTSIDE_SELECTORS = 23,
    VENUE_PRINTABLE = 8,
    FRONT_PRINTABLE = 2
};

typedef struct tally {
    size_t by_class[DUMP_NEW_NOT_COMPARED_YET + 1];
    size_t seen[64];
    size_t total;
    size_t unknown;
} tally;

static tally counts;
static evplan_kind demo_kinds[DEMO_PLAN_KINDS];
static evplan_ref demo_refs[DEMO_PLAN_REFS];
static evplan_instance demo_instances[DEMO_PLAN_INSTANCES];
static evreplay demo_replay;

static bool count_selector(void *context, const dump_new_selector *selector) {
    tally *found = context;
    const dump_new_row *row = dump_new_row_of(selector->declared->name);
    found->total++;
    if (row == NULL) {
        found->unknown++;
        return true;
    }
    found->by_class[row->kind]++;
    found->seen[row - dump_new_rows]++;
    return true;
}

static void walk_club(void) {
    dump_new_report report;
    memset(&counts, 0, sizeof counts);
    dumpkit_dump_new(&report);
    dump_new_walk(dumpkit_replay(), &club_application, count_selector, &counts);
}

static void t_every_selector_is_classified(ctest_t *test) {
    CHECK(test, dumpkit_prepare_empty());
    walk_club();
    CHECK_EQ_U64(test, counts.total, SELECTORS_IN_CLUB);
    CHECK_EQ_U64(test, counts.unknown, 0);
    CHECK_EQ_U64(test, counts.by_class[DUMP_NEW_COMPARED], COMPARED_IN_CLUB);
    CHECK_EQ_U64(test, counts.by_class[DUMP_NEW_DERIVED], DERIVED_IN_CLUB);
    CHECK_EQ_U64(test, counts.by_class[DUMP_NEW_STARTING_EMPTY], STARTING_IN_CLUB);
    CHECK_EQ_U64(test, counts.by_class[DUMP_NEW_NOT_COMPARED_YET], NOT_COMPARED_IN_CLUB);
}

typedef struct venue_tally {
    size_t venue;
    size_t classed;
    size_t printable;
    size_t printed;
} venue_tally;

static bool count_venue(void *context, const dump_new_selector *selector) {
    venue_tally *found = context;
    const dump_new_row *row = dump_new_row_of(selector->declared->name);
    if (selector->system != CLUB_VENUE) return true;
    found->venue++;
    if (row == NULL) return true;
    found->classed++;
    if (row->kind == DUMP_NEW_STARTING_EMPTY) return true;
    found->printable++;
    if (row->printed != NULL && dumpkit_count_prefix(row->printed) > 0) found->printed++;
    return true;
}

static void t_every_venue_selector_is_classified_and_has_a_printer(ctest_t *test) {
    dump_new_report report;
    venue_tally found = {0, 0, 0, 0};
    CHECK(test, dumpkit_prepare_empty());
    dumpkit_set_families(DUMP_NEW_VENUE);
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK(test, dump_new_walk(dumpkit_replay(), &club_application, count_venue, &found));
    CHECK_EQ_U64(test, found.venue, VENUE_SELECTORS);
    CHECK_EQ_U64(test, found.classed, found.venue);
    CHECK_EQ_U64(test, found.printable, VENUE_PRINTABLE);
    CHECK_EQ_U64(test, found.printed, found.printable);
}

static bool count_front(void *context, const dump_new_selector *selector) {
    venue_tally *found = context;
    const dump_new_row *row = dump_new_row_of(selector->declared->name);
    if (selector->system != CLUB_FRONT) return true;
    found->venue++;
    if (row == NULL) return true;
    found->classed++;
    if (row->kind == DUMP_NEW_STARTING_EMPTY) return true;
    found->printable++;
    if (row->printed != NULL && dumpkit_count_prefix(row->printed) > 0) found->printed++;
    return true;
}

static void t_every_front_selector_is_classified_and_has_a_printer(ctest_t *test) {
    dump_new_report report;
    venue_tally found = {0, 0, 0, 0};
    CHECK(test, dumpkit_prepare_empty());
    dumpkit_set_families(DUMP_NEW_NOTIFY);
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK(test, dump_new_walk(dumpkit_replay(), &club_application, count_front, &found));
    CHECK_EQ_U64(test, found.venue, FRONT_SELECTORS);
    CHECK_EQ_U64(test, found.classed, found.venue);
    CHECK_EQ_U64(test, found.printable, FRONT_PRINTABLE);
    CHECK_EQ_U64(test, found.printed, found.printable);
}

static void t_every_compared_and_derived_row_has_a_printer(ctest_t *test) {
    for (size_t row = 0; row < dump_new_row_count; row++) {
        dump_new_class kind = dump_new_rows[row].kind;
        bool printing = kind == DUMP_NEW_COMPARED || kind == DUMP_NEW_DERIVED;
        CHECK(test, (dump_new_rows[row].printed != NULL) == printing);
    }
    CHECK(test, strcmp(dump_new_row_of("notify.list")->printed, "notify.counts") == 0);
    CHECK(test, strcmp(dump_new_row_of("front.people")->printed, "front.people_counts") == 0);
}

typedef struct golden_text {
    const unsigned char *bytes;
    size_t length;
} golden_text;

static bool key_at(golden_text golden, size_t start, const char *key, size_t length) {
    if (start + length >= golden.length || memcmp(golden.bytes + start, key, length) != 0) return false;
    return golden.bytes[start + length] == ' ' || golden.bytes[start + length] == '\n';
}

static bool key_in_golden(const char *key, golden_text golden) {
    size_t length = strlen(key);
    bool line_start = true;
    for (size_t start = 0; start < golden.length; start++) {
        if (line_start && key_at(golden, start, key, length)) return true;
        line_start = golden.bytes[start] == '\n';
    }
    return false;
}

static bool key_of_an_old_dump(const char *key) {
    const golden_text goldens[] = {{golden_money_dump, golden_money_dump_len}, {golden_notify_dump, golden_notify_dump_len},
                                   {golden_rich_dump, golden_rich_dump_len}, {golden_seed_dump, golden_seed_dump_len},
                                   {golden_venue_dump, golden_venue_dump_len}};
    for (size_t golden = 0; golden < sizeof goldens / sizeof goldens[0]; golden++) {
        if (key_in_golden(key, goldens[golden])) return true;
    }
    return false;
}

static bool key_of_a_compared_selector(const char *key) {
    for (size_t row = 0; row < dump_new_row_count; row++) {
        const char *printed = dump_new_rows[row].printed;
        if (dump_new_rows[row].kind != DUMP_NEW_COMPARED || printed == NULL) continue;
        if (strcmp(key, printed) == 0) return true;
    }
    return key_of_an_old_dump(key);
}

static bool key_of_a_known_family(const char *key) {
    static const char *const families[] = {"labour.", "money.venue_", "front.", "payreq.", "watch.", "monthcheck.", "monthchange.", "money_venue.",
                                           "viva_sync.", "outside_venue.", "outside_money."};
    for (size_t family = 0; family < sizeof families / sizeof families[0]; family++) {
        if (strncmp(key, families[family], strlen(families[family])) == 0) return true;
    }
    return false;
}

static void t_the_list_without_old_lines_holds_no_key_of_a_compared_selector(ctest_t *test) {
    CHECK(test, dump_new_no_old_key_count > 0);
    for (size_t key = 0; key < dump_new_no_old_key_count; key++) {
        CHECK(test, !key_of_a_compared_selector(dump_new_no_old_keys[key]));
        CHECK(test, key_of_a_known_family(dump_new_no_old_keys[key]));
    }
    CHECK(test, key_of_a_compared_selector("money.sales_night"));
    CHECK(test, key_of_a_compared_selector("monthend.counts"));
    CHECK(test, !key_of_a_compared_selector("money.sales"));
}

typedef struct system_tally {
    size_t by_system[CLUB_SYSTEMS];
    size_t not_compared[CLUB_SYSTEMS];
    size_t named_wrongly;
} system_tally;

static bool task_of_the_system(uint16_t system, const char *task) {
    if (system == CLUB_MONEY) return strcmp(task, "T651d") == 0;
    if (system != CLUB_OUTSIDE) return false;
    return strcmp(task, "T677a") == 0 || strcmp(task, "T677b") == 0 || strcmp(task, "T677c") == 0 || strcmp(task, "T677d") == 0;
}

static bool count_by_system(void *context, const dump_new_selector *selector) {
    system_tally *found = context;
    const dump_new_row *row = dump_new_row_of(selector->declared->name);
    found->by_system[selector->system]++;
    if (row == NULL || row->kind != DUMP_NEW_NOT_COMPARED_YET) return true;
    found->not_compared[selector->system]++;
    if (!task_of_the_system(selector->system, row->compared_by)) found->named_wrongly++;
    return true;
}

static void t_the_not_compared_yet_class_is_empty_for_venue_notify_and_front(ctest_t *test) {
    dump_new_report report;
    system_tally found;
    memset(&found, 0, sizeof found);
    CHECK(test, dumpkit_prepare_empty());
    dumpkit_dump_new(&report);
    CHECK(test, dump_new_walk(dumpkit_replay(), &club_application, count_by_system, &found));
    CHECK_EQ_U64(test, found.by_system[CLUB_MONEY], MONEY_SELECTORS);
    CHECK_EQ_U64(test, found.by_system[CLUB_OUTSIDE], OUTSIDE_SELECTORS);
    CHECK_EQ_U64(test, found.not_compared[CLUB_VENUE], 0);
    CHECK_EQ_U64(test, found.not_compared[CLUB_FRONT], 0);
    CHECK_EQ_U64(test, found.not_compared[CLUB_MONEY], 0);
    CHECK_EQ_U64(test, found.not_compared[CLUB_OUTSIDE], NOT_COMPARED_IN_CLUB);
    CHECK_EQ_U64(test, found.named_wrongly, 0);
    CHECK(test, dump_new_row_of("notify.list")->kind == DUMP_NEW_COMPARED);
}

static void t_only_a_row_not_compared_yet_names_the_task_that_compares_it(ctest_t *test) {
    for (size_t row = 0; row < dump_new_row_count; row++) {
        bool waiting = dump_new_rows[row].kind == DUMP_NEW_NOT_COMPARED_YET;
        CHECK(test, (dump_new_rows[row].compared_by != NULL) == waiting);
    }
    CHECK(test, dump_new_row_of("books.book")->compared_by == NULL);
    CHECK(test, dump_new_row_of("icash.receipts")->compared_by == NULL);
    CHECK(test, dump_new_row_of("outside.status")->compared_by == NULL);
    CHECK(test, dump_new_row_of("outside.venue")->compared_by == NULL);
    CHECK(test, dump_new_row_of("outside.money")->kind == DUMP_NEW_DERIVED);
}

static void t_every_class_row_names_a_selector_of_the_application(ctest_t *test) {
    CHECK(test, dumpkit_prepare_empty());
    walk_club();
    for (size_t row = 0; row < dump_new_row_count; row++) CHECK(test, counts.seen[row] > 0);
}

static void t_a_row_is_named_once(ctest_t *test) {
    for (size_t first = 0; first < dump_new_row_count; first++) {
        for (size_t second = first + 1u; second < dump_new_row_count; second++) {
            CHECK(test, strcmp(dump_new_rows[first].name, dump_new_rows[second].name) != 0);
        }
    }
    CHECK(test, dump_new_row_of("no.such.selector") == NULL);
    CHECK(test, dump_new_row_of(NULL) == NULL);
}

static void t_an_unclassified_selector_stops_the_dump(ctest_t *test) {
    evwire_report wiring;
    dump_new_report report;
    evplan_args args = {.application = &demo_application, .mode = EVWIRE_BENCH,
                        .tables = {.kinds = demo_kinds, .kind_cap = DEMO_PLAN_KINDS, .refs = demo_refs,
                                   .ref_cap = DEMO_PLAN_REFS, .instances = demo_instances,
                                   .instance_cap = DEMO_PLAN_INSTANCES}};
    memset(&demo_replay, 0, sizeof demo_replay);
    CHECK_EQ_I64(test, evplan_build(&demo_replay.plan, &args, &wiring), EVPLAN_OK);
    memset(&report, 0, sizeof report);
    CHECK_EQ_I64(test, dump_new_classify(&demo_replay, &demo_application, &report), DUMP_NEW_UNCLASSIFIED);
    CHECK(test, report.selector != NULL);
    CHECK(test, dump_new_row_of(report.selector) == NULL);
}

static void t_an_unbuilt_plan_walks_nothing(ctest_t *test) {
    dump_new_report report;
    memset(&demo_replay, 0, sizeof demo_replay);
    memset(&report, 0, sizeof report);
    CHECK_EQ_I64(test, dump_new_classify(&demo_replay, &demo_application, &report), DUMP_NEW_SELECTOR);
    CHECK(test, !dump_new_walk(NULL, &demo_application, count_selector, &counts));
}

CTEST_SUITE("dump_new_classes", {"every_selector_is_classified", t_every_selector_is_classified},
            {"every_venue_selector_is_classified_and_has_a_printer", t_every_venue_selector_is_classified_and_has_a_printer},
            {"every_front_selector_is_classified_and_has_a_printer", t_every_front_selector_is_classified_and_has_a_printer},
            {"every_compared_and_derived_row_has_a_printer", t_every_compared_and_derived_row_has_a_printer},
            {"the_list_without_old_lines_holds_no_key_of_a_compared_selector",
             t_the_list_without_old_lines_holds_no_key_of_a_compared_selector},
            {"every_class_row_names_a_selector_of_the_application",
             t_every_class_row_names_a_selector_of_the_application},
            {"a_row_is_named_once", t_a_row_is_named_once},
            {"the_not_compared_yet_class_is_empty_for_venue_notify_and_front",
             t_the_not_compared_yet_class_is_empty_for_venue_notify_and_front},
            {"only_a_row_not_compared_yet_names_the_task_that_compares_it",
             t_only_a_row_not_compared_yet_names_the_task_that_compares_it},
            {"an_unclassified_selector_stops_the_dump", t_an_unclassified_selector_stops_the_dump},
            {"an_unbuilt_plan_walks_nothing", t_an_unbuilt_plan_walks_nothing})
