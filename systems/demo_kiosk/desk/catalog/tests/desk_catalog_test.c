#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/desk/catalog/desk_lock.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= desk_lock_len; position++) {
        bool starts_line = position == 0 || desk_lock[position - 1] == '\n';
        if (starts_line && memcmp(desk_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_catalog_is_kiosk_desk_in_scope_one_with_four_entries(ctest_t *test) {
    CHECK_EQ_STR(test, desk_catalog.name, "kiosk.desk");
    CHECK_EQ_U64(test, desk_catalog.scope, 1);
    CHECK_EQ_U64(test, desk_catalog.entry_count, 4);
    CHECK_EQ_U64(test, desk_catalog.library_count, 1);
    CHECK(test, desk_catalog.libraries[0] == &roll_library);
}

static void t_kinds_are_numbered_from_the_scope_base(ctest_t *test) {
    CHECK_EQ_U64(test, DESK_ASK, 4096);
    CHECK_EQ_U64(test, DESK_WAITING, 4097);
    CHECK_EQ_U64(test, DESK_ANSWER, 4098);
    CHECK_EQ_U64(test, DESK_ROLL_PRESENT, 4099);
}

static void t_each_kind_resolves_to_its_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&desk_catalog, DESK_ASK) == &desk_ask_entry);
    CHECK(test, evcat_entry(&desk_catalog, DESK_WAITING) == &desk_waiting_entry);
    CHECK(test, evcat_entry(&desk_catalog, DESK_ANSWER) == &desk_answer_entry);
    CHECK(test, evcat_entry(&desk_catalog, DESK_ROLL_PRESENT) == &roll_present_entry);
}

static void t_kinds_past_the_last_entry_and_of_other_scopes_have_no_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&desk_catalog, DESK_ROLL_PRESENT + 1) == NULL);
    CHECK(test, evcat_entry(&desk_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&desk_catalog, 2 * EV_SCOPE_KINDS) == NULL);
}

static void t_catalog_layout_holds_with_the_library_entry(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&desk_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("lock 1 kiosk.desk 1\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 desk.ask "), 1);
    CHECK_EQ_U64(test, count_lines("1 desk.waiting "), 1);
    CHECK_EQ_U64(test, count_lines("2 desk.answer "), 1);
    CHECK_EQ_U64(test, count_lines("3 roll.present "), 1);
    CHECK_EQ_U64(test, count_lines("head 4 "), 1);
}

static void t_lock_holds_the_hashes_and_the_head_of_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("0 desk.ask 67bc7c7a9002a2b808dd1cdc718b8262295a456bfb4f49a5af99d441e93bdb1b\n"), 1);
    CHECK_EQ_U64(test, count_lines("1 desk.waiting c8917c5286ac9eecf22a0f97fcf0a4f1a737bd3032a938ee0e32ec7cbdf633e1\n"), 1);
    CHECK_EQ_U64(test, count_lines("2 desk.answer 6979e5a72dee58bdcf11c3acba34a139e54abf45cc3efd7b75054677902d5f02\n"), 1);
    CHECK_EQ_U64(test, count_lines("3 roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83\n"), 1);
    CHECK_EQ_U64(test, count_lines("head 4 097f85c15312ac62bf1266a0f66db726d2f3700c96ed8449c0605c907c65fd46\n"), 1);
}

static void t_lock_holds_every_range_and_none_for_counter_and_amount(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("range "), 7);
    CHECK_EQ_U64(test, count_lines("range field request 0 255\n"), 3);
    CHECK_EQ_U64(test, count_lines("range field label_bytes 0 32\n"), 2);
    CHECK_EQ_U64(test, count_lines("range field outcome 1 6\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field system 1 16\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field counter"), 0);
    CHECK_EQ_U64(test, count_lines("range field amount"), 0);
}

static void t_lock_head_is_the_chain_of_its_four_hashes(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&desk_catalog, 4, head));
    CHECK(test, evcat_head(&desk_catalog, 1, head));
    CHECK(test, !evcat_head(&desk_catalog, 5, head));
}

CTEST_SUITE("desk_catalog",
            {"catalog_is_kiosk_desk_in_scope_one_with_four_entries",
             t_catalog_is_kiosk_desk_in_scope_one_with_four_entries},
            {"kinds_are_numbered_from_the_scope_base", t_kinds_are_numbered_from_the_scope_base},
            {"each_kind_resolves_to_its_entry", t_each_kind_resolves_to_its_entry},
            {"kinds_past_the_last_entry_and_of_other_scopes_have_no_entry",
             t_kinds_past_the_last_entry_and_of_other_scopes_have_no_entry},
            {"catalog_layout_holds_with_the_library_entry", t_catalog_layout_holds_with_the_library_entry},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_holds_the_hashes_and_the_head_of_the_plan", t_lock_holds_the_hashes_and_the_head_of_the_plan},
            {"lock_holds_every_range_and_none_for_counter_and_amount",
             t_lock_holds_every_range_and_none_for_counter_and_amount},
            {"lock_head_is_the_chain_of_its_four_hashes", t_lock_head_is_the_chain_of_its_four_hashes})
