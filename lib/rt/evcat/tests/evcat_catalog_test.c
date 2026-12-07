#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evcat/tests/fixtures/fixtures.h"
#include "lib/rt/evcat/tests/kit.h"
#include "lib/rt/evdecl/evdecl.h"

static void check_rc(ctest_t *test, const ev_catalog *catalog, evcat_rc want, uint16_t entry) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(catalog, &report), want);
    CHECK_EQ_I64(test, report.result, want);
    CHECK_EQ_U64(test, report.entry, entry);
}

static void t_ok_for_every_fixture_catalog(ctest_t *test) {
    check_rc(test, &ev_rt_catalog, EVCAT_OK, EVCAT_NO_INDEX);
    check_rc(test, &evcat_counts_catalog, EVCAT_OK, EVCAT_NO_INDEX);
    check_rc(test, &evcat_desk_catalog, EVCAT_OK, EVCAT_NO_INDEX);
    check_rc(test, &evcat_kiosk_foreign_catalog, EVCAT_OK, EVCAT_NO_INDEX);
    check_rc(test, &evcat_roll_library, EVCAT_OK, EVCAT_NO_INDEX);
    CHECK_EQ_I64(test, evcat_check(&evcat_counts_catalog, NULL), EVCAT_OK);
}

static void t_arg_for_null_catalog_lists_and_entries(ctest_t *test) {
    kit_catalog *copy = kit_catalog_copy(0, &evcat_counts_catalog);
    check_rc(test, NULL, EVCAT_ARG, EVCAT_NO_INDEX);
    copy->entries[2] = NULL;
    check_rc(test, &copy->catalog, EVCAT_ARG, 2);
    copy->catalog.entries = NULL;
    check_rc(test, &copy->catalog, EVCAT_ARG, EVCAT_NO_INDEX);
    copy = kit_catalog_copy(0, &evcat_counts_catalog);
    copy->catalog.libraries = NULL;
    check_rc(test, &copy->catalog, EVCAT_ARG, EVCAT_NO_INDEX);
    copy = kit_catalog_copy(0, &evcat_counts_catalog);
    copy->libraries[0] = NULL;
    check_rc(test, &copy->catalog, EVCAT_ARG, EVCAT_NO_INDEX);
}

static void t_arg_for_field_lists_null_with_count(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_add_entry);
    evcat_report report;
    copy->entry.fields = NULL;
    CHECK_EQ_I64(test, evcat_entry_check(&copy->entry, &report), EVCAT_ARG);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
    copy = kit_entry_copy(0, &probe_nested_entry);
    copy->entry.tail_fields = NULL;
    CHECK_EQ_I64(test, evcat_entry_check(&copy->entry, &report), EVCAT_ARG);
    CHECK_EQ_I64(test, evcat_entry_check(NULL, NULL), EVCAT_ARG);
}

static void t_catalog_name_breaking_its_form(ctest_t *test) {
    static const char *const bad_subsystem[] = {"tally", "tally.counts.more", "Tally.counts", "tally..counts", NULL};
    kit_catalog *copy = kit_catalog_copy(0, &evcat_counts_catalog);
    for (size_t index = 0; index < sizeof bad_subsystem / sizeof bad_subsystem[0]; index++) {
        copy->catalog.name = bad_subsystem[index];
        check_rc(test, &copy->catalog, EVCAT_CATALOG_NAME, EVCAT_NO_INDEX);
    }
    copy = kit_catalog_copy(0, &evcat_kiosk_foreign_catalog);
    copy->catalog.name = "kiosk.abroad";
    check_rc(test, &copy->catalog, EVCAT_CATALOG_NAME, EVCAT_NO_INDEX);
    copy = kit_catalog_copy(0, &evcat_roll_library);
    copy->catalog.name = "roll.call";
    check_rc(test, &copy->catalog, EVCAT_CATALOG_NAME, EVCAT_NO_INDEX);
    copy->catalog.name = "a_library_name_that_runs_past_forty_seven_bytes_";
    check_rc(test, &copy->catalog, EVCAT_CATALOG_NAME, EVCAT_NO_INDEX);
}

static void t_scope_outside_the_forms_or_runtime_misnamed(ctest_t *test) {
    static const uint16_t bad_scopes[] = {6, 13, 14, 17, UINT16_MAX};
    kit_catalog *copy = kit_catalog_copy(0, &evcat_counts_catalog);
    for (size_t index = 0; index < sizeof bad_scopes / sizeof bad_scopes[0]; index++) {
        copy->catalog.scope = bad_scopes[index];
        check_rc(test, &copy->catalog, EVCAT_SCOPE, EVCAT_NO_INDEX);
    }
    copy = kit_catalog_copy(0, &ev_rt_catalog);
    copy->catalog.name = "runtime";
    check_rc(test, &copy->catalog, EVCAT_SCOPE, EVCAT_NO_INDEX);
    copy->catalog.name = "rt";
    check_rc(test, &copy->catalog, EVCAT_OK, EVCAT_NO_INDEX);
}

static void t_too_many_entries_libraries_or_fields(ctest_t *test) {
    kit_catalog *copy = kit_catalog_copy(0, &evcat_counts_catalog);
    kit_entry *wide = kit_entry_copy(0, &evcat_counts_added_entry);
    copy->catalog.entry_count = 0;
    check_rc(test, &copy->catalog, EVCAT_TOO_MANY, EVCAT_NO_INDEX);
    copy->catalog.entry_count = EV_MAX_ENTRIES + 1;
    check_rc(test, &copy->catalog, EVCAT_TOO_MANY, EVCAT_NO_INDEX);
    copy = kit_catalog_copy(0, &evcat_counts_catalog);
    copy->catalog.library_count = EV_MAX_LIBRARIES + 1;
    check_rc(test, &copy->catalog, EVCAT_TOO_MANY, EVCAT_NO_INDEX);
    wide->entry.field_count = EV_MAX_FIELDS + 1;
    CHECK_EQ_I64(test, evcat_entry_check(&wide->entry, NULL), EVCAT_TOO_MANY);
    wide = kit_entry_copy(0, &probe_nested_entry);
    wide->entry.tail_field_count = EV_MAX_FIELDS + 1;
    CHECK_EQ_I64(test, evcat_entry_check(&wide->entry, NULL), EVCAT_TOO_MANY);
}

enum { NAME_ROOM = 16 };

static char many_names[EV_MAX_ENTRIES][NAME_ROOM];
static ev_entry many_entries[EV_MAX_ENTRIES];

static void name_entry(uint16_t index) {
    uint16_t rest = index;
    memcpy(many_names[index], "many.e", 6);
    for (size_t digit = 0; digit < 4; digit++) {
        many_names[index][9 - digit] = (char)('0' + rest % 10);
        rest /= 10;
    }
    many_entries[index] = evcat_counts_added_entry;
    many_entries[index].name = many_names[index];
}

static void t_most_entries_a_catalog_may_hold(ctest_t *test) {
    kit_catalog *copy = kit_catalog_of("kiosk.foreign", EV_SCOPE_FOREIGN, &evcat_counts_added_entry);
    copy->catalog.entry_count = EV_MAX_ENTRIES;
    for (uint16_t index = 0; index < EV_MAX_ENTRIES; index++) {
        name_entry(index);
        copy->entries[index] = &many_entries[index];
    }
    check_rc(test, &copy->catalog, EVCAT_OK, EVCAT_NO_INDEX);
    CHECK(test, evcat_entry(&copy->catalog, EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + EV_MAX_ENTRIES - 1) != NULL);
    CHECK(test, evcat_entry(&copy->catalog, EV_NO_KIND) == NULL);
    copy->entries[EV_MAX_ENTRIES - 1] = &evcat_counts_added_entry;
    many_entries[7].name = "counts.added";
    check_rc(test, &copy->catalog, EVCAT_ENTRY_TWICE, EV_MAX_ENTRIES - 1);
}

static void t_entry_name_grammar_and_runtime_prefix(ctest_t *test) {
    static const char *const bad_names[] = {"add", "counts.", ".add", "counts.Add", "counts.9add", "", NULL};
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_added_entry);
    kit_catalog *runtime;
    for (size_t index = 0; index < sizeof bad_names / sizeof bad_names[0]; index++) {
        copy->entry.name = bad_names[index];
        CHECK_EQ_I64(test, evcat_entry_check(&copy->entry, NULL), EVCAT_ENTRY_NAME);
    }
    copy->entry.name = "counts.added";
    runtime = kit_catalog_copy(0, &ev_rt_catalog);
    runtime->entries[1] = &copy->entry;
    check_rc(test, &runtime->catalog, EVCAT_ENTRY_NAME, 1);
    copy->entry.name = "rt.added";
    check_rc(test, &runtime->catalog, EVCAT_OK, EVCAT_NO_INDEX);
}

static void t_entry_twice_by_name(ctest_t *test) {
    kit_catalog *copy = kit_catalog_copy(0, &evcat_counts_catalog);
    kit_entry *twin = kit_entry_copy(0, &evcat_counts_refused_entry);
    twin->entry.name = "counts.add";
    copy->entries[2] = &twin->entry;
    check_rc(test, &copy->catalog, EVCAT_ENTRY_TWICE, 2);
}

static void t_border_or_use_outside_enum_or_internal_where_listed(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_added_entry);
    kit_catalog *foreign;
    copy->entry.border = (ev_border)0;
    CHECK_EQ_I64(test, evcat_entry_check(&copy->entry, NULL), EVCAT_BORDER);
    copy->entry.border = EV_INTERNAL;
    copy->entry.use = (ev_use)3;
    CHECK_EQ_I64(test, evcat_entry_check(&copy->entry, NULL), EVCAT_BORDER);
    copy->entry.use = EV_RECORDED_ONLY;
    CHECK_EQ_I64(test, evcat_entry_check(&copy->entry, NULL), EVCAT_OK);
    foreign = kit_catalog_copy(0, &evcat_kiosk_foreign_catalog);
    foreign->entries[1] = &copy->entry;
    check_rc(test, &foreign->catalog, EVCAT_BORDER, 1);
    foreign = kit_catalog_of("roll", EV_SCOPE_LIBRARY, &evcat_desk_waiting_entry);
    check_rc(test, &foreign->catalog, EVCAT_BORDER, 0);
}

static void t_library_rules(ctest_t *test) {
    kit_catalog *copy = kit_catalog_copy(0, &evcat_counts_catalog);
    kit_entry *stranger = kit_entry_copy(0, &evcat_roll_present_entry);
    copy->entries[3] = &stranger->entry;
    check_rc(test, &copy->catalog, EVCAT_LIBRARY, 3);
    copy = kit_catalog_copy(0, &evcat_counts_catalog);
    copy->catalog.library_count = 0;
    check_rc(test, &copy->catalog, EVCAT_LIBRARY, 3);
    copy = kit_catalog_copy(0, &evcat_roll_library);
    copy->libraries[0] = &evcat_roll_library;
    copy->catalog.library_count = 1;
    check_rc(test, &copy->catalog, EVCAT_LIBRARY, EVCAT_NO_INDEX);
    copy = kit_catalog_of("roll", EV_SCOPE_LIBRARY, &evcat_counts_added_entry);
    check_rc(test, &copy->catalog, EVCAT_LIBRARY, 0);
}

static void t_library_listed_must_be_a_valid_library(ctest_t *test) {
    kit_catalog *library = kit_catalog_of("roll", EV_SCOPE_LIBRARY, &evcat_counts_added_entry);
    kit_catalog *copy = kit_catalog_copy(1, &evcat_counts_catalog);
    copy->libraries[0] = &library->catalog;
    check_rc(test, &copy->catalog, EVCAT_LIBRARY, EVCAT_NO_INDEX);
    copy->libraries[0] = &evcat_kiosk_foreign_catalog;
    check_rc(test, &copy->catalog, EVCAT_LIBRARY, EVCAT_NO_INDEX);
    copy = kit_catalog_copy(1, &evcat_kiosk_foreign_catalog);
    copy->libraries[0] = &evcat_roll_library;
    copy->catalog.library_count = 1;
    check_rc(test, &copy->catalog, EVCAT_LIBRARY, EVCAT_NO_INDEX);
}

static void t_entry_lookup_by_kind(ctest_t *test) {
    CHECK(test, evcat_entry(&evcat_counts_catalog, 4096) == &evcat_counts_add_entry);
    CHECK(test, evcat_entry(&evcat_counts_catalog, 4099) == &evcat_roll_present_entry);
    CHECK(test, evcat_entry(&evcat_counts_catalog, 4110) == NULL);
    CHECK(test, evcat_entry(&evcat_counts_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&evcat_kiosk_foreign_catalog, 15 * 4096 + 2) == &evcat_counts_refused_entry);
    CHECK(test, evcat_entry(&evcat_roll_library, 0) == NULL);
    CHECK(test, evcat_entry(NULL, 4096) == NULL);
}

static void t_first_failure_is_reported(ctest_t *test) {
    kit_catalog *copy = kit_catalog_copy(0, &evcat_counts_catalog);
    kit_entry *first = kit_entry_copy(0, &evcat_counts_added_entry);
    kit_entry *second = kit_entry_copy(1, &evcat_counts_refused_entry);
    first->fields[3].role = EV_TAIL_PART;
    first->entry.fixed_bytes = 300;
    second->entry.name = "counts.added";
    copy->entries[1] = &first->entry;
    copy->entries[2] = &second->entry;
    check_rc(test, &copy->catalog, EVCAT_PADDING, 1);
    first->entry.fixed_bytes = 24;
    check_rc(test, &copy->catalog, EVCAT_TAIL, 1);
    first->fields[3].role = EV_RESERVED;
    check_rc(test, &copy->catalog, EVCAT_ENTRY_TWICE, 2);
}

CTEST_SUITE("evcat_catalog",
            {"ok_for_every_fixture_catalog", t_ok_for_every_fixture_catalog},
            {"arg_for_null_catalog_lists_and_entries", t_arg_for_null_catalog_lists_and_entries},
            {"arg_for_field_lists_null_with_count", t_arg_for_field_lists_null_with_count},
            {"catalog_name_breaking_its_form", t_catalog_name_breaking_its_form},
            {"scope_outside_the_forms_or_runtime_misnamed", t_scope_outside_the_forms_or_runtime_misnamed},
            {"too_many_entries_libraries_or_fields", t_too_many_entries_libraries_or_fields},
            {"most_entries_a_catalog_may_hold", t_most_entries_a_catalog_may_hold},
            {"entry_name_grammar_and_runtime_prefix", t_entry_name_grammar_and_runtime_prefix},
            {"entry_twice_by_name", t_entry_twice_by_name},
            {"border_or_use_outside_enum_or_internal_where_listed", t_border_or_use_outside_enum_or_internal_where_listed},
            {"library_rules", t_library_rules},
            {"library_listed_must_be_a_valid_library", t_library_listed_must_be_a_valid_library},
            {"entry_lookup_by_kind", t_entry_lookup_by_kind},
            {"first_failure_is_reported", t_first_failure_is_reported})
