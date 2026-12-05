#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/catalog/counts_lock.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= counts_lock_len; position++) {
        bool starts_line = position == 0 || counts_lock[position - 1] == '\n';
        if (starts_line && memcmp(counts_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_catalog_is_tally_counts_in_scope_one_with_fifteen_entries(ctest_t *test) {
    CHECK_EQ_STR(test, counts_catalog.name, "tally.counts");
    CHECK_EQ_U64(test, counts_catalog.scope, 1);
    CHECK_EQ_U64(test, counts_catalog.entry_count, 15);
    CHECK_EQ_U64(test, counts_catalog.library_count, 5);
    CHECK(test, counts_catalog.libraries[0] == &roll_library);
    CHECK(test, counts_catalog.libraries[1] == &clock_library);
    CHECK(test, counts_catalog.libraries[2] == &call_library);
    CHECK(test, counts_catalog.libraries[3] == &declare_library);
    CHECK(test, counts_catalog.libraries[4] == &caller_library);
}

static void t_kinds_are_numbered_from_the_scope_base(ctest_t *test) {
    CHECK_EQ_U64(test, COUNTS_ADD, 4096);
    CHECK_EQ_U64(test, COUNTS_ADDED, 4097);
    CHECK_EQ_U64(test, COUNTS_REFUSED, 4098);
    CHECK_EQ_U64(test, COUNTS_ROLL_PRESENT, 4099);
}

static void t_the_ten_new_kinds_follow_the_old_without_a_gap(ctest_t *test) {
    CHECK_EQ_U64(test, COUNTS_ASK_ADD, 4100);
    CHECK_EQ_U64(test, COUNTS_ASK_SHOW, 4101);
    CHECK_EQ_U64(test, COUNTS_ANSWERED, 4102);
    CHECK_EQ_U64(test, COUNTS_CLOCK_TICK, 4103);
    CHECK_EQ_U64(test, COUNTS_CALL_ASKED, 4104);
    CHECK_EQ_U64(test, COUNTS_CALL_REPLY, 4105);
    CHECK_EQ_U64(test, COUNTS_DECLARE_ROW, 4106);
    CHECK_EQ_U64(test, COUNTS_CALLER_ASK, 4107);
    CHECK_EQ_U64(test, COUNTS_CALLER_KNOWN, 4108);
    CHECK_EQ_U64(test, COUNTS_CALLER_REFUSED, 4109);
    CHECK_EQ_U64(test, COUNTS_CLOCK_WAKE, 4110);
}

static void t_each_kind_resolves_to_its_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&counts_catalog, COUNTS_ADD) == &counts_add_entry);
    CHECK(test, evcat_entry(&counts_catalog, COUNTS_ADDED) == &counts_added_entry);
    CHECK(test, evcat_entry(&counts_catalog, COUNTS_REFUSED) == &counts_refused_entry);
    CHECK(test, evcat_entry(&counts_catalog, COUNTS_ROLL_PRESENT) == &roll_present_entry);
}

static void t_each_new_kind_resolves_to_its_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&counts_catalog, COUNTS_ASK_ADD) == &counts_ask_add_entry);
    CHECK(test, evcat_entry(&counts_catalog, COUNTS_ASK_SHOW) == &counts_ask_show_entry);
    CHECK(test, evcat_entry(&counts_catalog, COUNTS_ANSWERED) == &counts_answered_entry);
}

static void t_each_library_kind_resolves_to_its_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&counts_catalog, COUNTS_CLOCK_TICK) == &clock_tick_entry);
    CHECK(test, evcat_entry(&counts_catalog, COUNTS_CALL_ASKED) == &call_asked_entry);
    CHECK(test, evcat_entry(&counts_catalog, COUNTS_CALL_REPLY) == &call_reply_entry);
    CHECK(test, evcat_entry(&counts_catalog, COUNTS_DECLARE_ROW) == &declare_row_entry);
    CHECK(test, evcat_entry(&counts_catalog, COUNTS_CALLER_ASK) == &caller_ask_entry);
    CHECK(test, evcat_entry(&counts_catalog, COUNTS_CALLER_KNOWN) == &caller_known_entry);
    CHECK(test, evcat_entry(&counts_catalog, COUNTS_CALLER_REFUSED) == &caller_refused_entry);
    CHECK(test, evcat_entry(&counts_catalog, COUNTS_CLOCK_WAKE) == &clock_wake_entry);
}

static void t_kinds_past_the_last_entry_and_of_other_scopes_have_no_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&counts_catalog, COUNTS_CLOCK_WAKE + 1) == NULL);
    CHECK(test, evcat_entry(&counts_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&counts_catalog, 2 * EV_SCOPE_KINDS) == NULL);
}

static void t_catalog_layout_holds_with_the_library_entry(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&counts_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("lock 1 tally.counts 1\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 counts.add "), 1);
    CHECK_EQ_U64(test, count_lines("1 counts.added "), 1);
    CHECK_EQ_U64(test, count_lines("2 counts.refused "), 1);
    CHECK_EQ_U64(test, count_lines("3 roll.present "), 1);
    CHECK_EQ_U64(test, count_lines("4 counts.ask_add "), 1);
    CHECK_EQ_U64(test, count_lines("5 counts.ask_show "), 1);
    CHECK_EQ_U64(test, count_lines("6 counts.answered "), 1);
    CHECK_EQ_U64(test, count_lines("7 clock.tick "), 1);
    CHECK_EQ_U64(test, count_lines("8 call.asked "), 1);
    CHECK_EQ_U64(test, count_lines("9 call.reply "), 1);
    CHECK_EQ_U64(test, count_lines("10 declare.row "), 1);
    CHECK_EQ_U64(test, count_lines("11 caller.ask "), 1);
    CHECK_EQ_U64(test, count_lines("12 caller.known "), 1);
    CHECK_EQ_U64(test, count_lines("13 caller.refused "), 1);
    CHECK_EQ_U64(test, count_lines("14 clock.wake "), 1);
    CHECK_EQ_U64(test, count_lines("head 15 "), 1);
}

static void t_lock_holds_the_hashes_and_the_head_of_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("0 counts.add 2cca27c1b8aa38ee28f27620054b4b0fbb27c54a9b70ae602ff518bf1bbe0e63\n"), 1);
    CHECK_EQ_U64(test, count_lines("1 counts.added 4f24554a1848cdacdcfcf3ed3da2e693c142ae5d0ffad3a0a5a30ce851e256f2\n"), 1);
    CHECK_EQ_U64(test, count_lines("2 counts.refused 4a8d03e211073fe79c8654829e5d1e141906da60edbd21375c797a50058659a3\n"), 1);
    CHECK_EQ_U64(test, count_lines("3 roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83\n"), 1);
    CHECK_EQ_U64(test, count_lines("head 15 6b0d98cb6b64be07a97156f499a3180dc514aa3ce4fb385f3546e6b1b9300d77\n"), 1);
}

static void t_lock_holds_every_range_and_none_for_the_refused_counter(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("range "), 50);
    CHECK_EQ_U64(test, count_lines("range field counter 1 1000\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field amount -1000 1000\n"), 3);
    CHECK_EQ_U64(test, count_lines("range field total -5000 5000\n"), 2);
    CHECK_EQ_U64(test, count_lines("range field counter 1 64\n"), 3);
    CHECK_EQ_U64(test, count_lines("range field reason 1 2\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field label_bytes 0 32\n"), 2);
    CHECK_EQ_U64(test, count_lines("range field system 1 16\n"), 1);
}

static void t_lock_head_is_the_chain_of_its_fifteen_hashes(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&counts_catalog, 15, head));
    CHECK(test, evcat_head(&counts_catalog, 4, head));
    CHECK(test, evcat_head(&counts_catalog, 1, head));
    CHECK(test, !evcat_head(&counts_catalog, 16, head));
}

CTEST_SUITE("counts_catalog",
            {"catalog_is_tally_counts_in_scope_one_with_fifteen_entries",
             t_catalog_is_tally_counts_in_scope_one_with_fifteen_entries},
            {"kinds_are_numbered_from_the_scope_base", t_kinds_are_numbered_from_the_scope_base},
            {"the_ten_new_kinds_follow_the_old_without_a_gap", t_the_ten_new_kinds_follow_the_old_without_a_gap},
            {"each_kind_resolves_to_its_entry", t_each_kind_resolves_to_its_entry},
            {"each_new_kind_resolves_to_its_entry", t_each_new_kind_resolves_to_its_entry},
            {"each_library_kind_resolves_to_its_entry", t_each_library_kind_resolves_to_its_entry},
            {"kinds_past_the_last_entry_and_of_other_scopes_have_no_entry",
             t_kinds_past_the_last_entry_and_of_other_scopes_have_no_entry},
            {"catalog_layout_holds_with_the_library_entry", t_catalog_layout_holds_with_the_library_entry},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_holds_the_hashes_and_the_head_of_the_plan", t_lock_holds_the_hashes_and_the_head_of_the_plan},
            {"lock_holds_every_range_and_none_for_the_refused_counter",
             t_lock_holds_every_range_and_none_for_the_refused_counter},
            {"lock_head_is_the_chain_of_its_fifteen_hashes", t_lock_head_is_the_chain_of_its_fifteen_hashes})
