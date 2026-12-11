#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/readsweep/readsweep.h"

static readsweep_ids ids;

static const char dump[] =
    "people.person id=1 active=1 name=\"Ann\" email=\"a@example.org\"\n"
    "people.person id=27 active=0 name=\"Bob\" email=\"b@example.org\"\n"
    "calendar.event id=00000100000000000000000000000000 start=1 end=2 brand=1\n"
    "reservations.record id=00010200000000000000000000000000 event=02000100000000000000000000000000\n"
    "feedback.request id=12 kind=1\n"
    "feedback.change id=12 at=1\n"
    "invoices.record id=7 seen=1\n"
    "bank.request id=3 requested_by=14\n"
    "pos.item key=5 pos_id=1101 price=1\n"
    "pos.item key=9 pos_id=0 price=1\n"
    "people.counts people=2\n"
    "calendar.event id=short start=1";

static void t_every_id_kind_is_shaped_for_its_read(ctest_t *test) {
    readsweep_reset(&ids);
    readsweep_collect(&ids, core_str_from_cstr(dump));
    CHECK_EQ_U64(test, ids.lists[READSWEEP_PEOPLE].count, 2);
    CHECK_EQ_STR(test, ids.lists[READSWEEP_PEOPLE].ids[1], "27");
    CHECK_EQ_U64(test, ids.lists[READSWEEP_EVENTS].count, 1);
    CHECK_EQ_STR(test, ids.lists[READSWEEP_EVENTS].ids[0], "00000100-0000-0000-0000-000000000000");
    CHECK_EQ_STR(test, ids.lists[READSWEEP_RESERVATIONS].ids[0], "00010200-0000-0000-0000-000000000000");
    CHECK_EQ_U64(test, ids.lists[READSWEEP_FEEDBACK].count, 1);
    CHECK_EQ_STR(test, ids.lists[READSWEEP_FEEDBACK].ids[0], "R-12");
    CHECK_EQ_STR(test, ids.lists[READSWEEP_INVOICES].ids[0], "7");
    CHECK_EQ_STR(test, ids.lists[READSWEEP_REQUESTS].ids[0], "3");
    CHECK_EQ_U64(test, ids.lists[READSWEEP_PRODUCTS].count, 2);
    CHECK_EQ_STR(test, ids.lists[READSWEEP_PRODUCTS].ids[0], "1101");
    CHECK_EQ_STR(test, ids.lists[READSWEEP_PRODUCTS].ids[1], "new-9");
}

static void t_a_full_list_counts_what_it_drops(ctest_t *test) {
    static char many[(READSWEEP_IDS + 2) * 24];
    size_t used = 0;
    readsweep_reset(&ids);
    for (unsigned index = 0; index < READSWEEP_IDS + 2u; index++) {
        used += (size_t)snprintf(many + used, sizeof many - used, "invoices.record id=%u\n", index + 1u);
    }
    readsweep_collect(&ids, (core_str_t){many, used});
    CHECK_EQ_U64(test, ids.lists[READSWEEP_INVOICES].count, READSWEEP_IDS);
    CHECK_EQ_U64(test, ids.lists[READSWEEP_INVOICES].dropped, 2);
}

static void t_a_value_of_the_wrong_shape_is_skipped(ctest_t *test) {
    readsweep_reset(&ids);
    readsweep_collect(&ids, core_str_from_cstr("invoices.record id=x7\nbank.request id=12345678901\nfeedback.request kind=1\n"));
    CHECK_EQ_U64(test, ids.lists[READSWEEP_INVOICES].count, 0);
    CHECK_EQ_U64(test, ids.lists[READSWEEP_REQUESTS].count, 0);
    CHECK_EQ_U64(test, ids.lists[READSWEEP_FEEDBACK].count, 0);
}

CTEST_SUITE("readsweep_ids", {"every_id_kind_is_shaped_for_its_read", t_every_id_kind_is_shaped_for_its_read},
            {"a_full_list_counts_what_it_drops", t_a_full_list_counts_what_it_drops},
            {"a_value_of_the_wrong_shape_is_skipped", t_a_value_of_the_wrong_shape_is_skipped})
