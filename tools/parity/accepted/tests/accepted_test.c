#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "tools/parity/accepted/bank.h"
#include "tools/parity/accepted/books.h"
#include "tools/parity/accepted/calendar.h"
#include "tools/parity/accepted/cash.h"
#include "tools/parity/accepted/d1.h"
#include "tools/parity/accepted/feedback.h"
#include "tools/parity/accepted/icash.h"
#include "tools/parity/accepted/invoices.h"
#include "tools/parity/accepted/money.h"
#include "tools/parity/accepted/monthend.h"
#include "tools/parity/accepted/notifications.h"
#include "tools/parity/accepted/people.h"
#include "tools/parity/accepted/reservations.h"
#include "tools/parity/accepted/sync.h"
#include "tools/parity/accepted/viva.h"

typedef struct accepted_file {
    const unsigned char *bytes;
    size_t length;
} accepted_file;

typedef struct lead_cases {
    uint32_t count;
    core_str_t case_id[64];
} lead_cases;

static void note_case(lead_cases *cases, core_str_t line) {
    core_str_t case_id;
    core_str_t tail;
    core_str_t rest = {line.ptr + 5, line.len - 5};
    if (!core_str_split_once(rest, core_str_from_cstr(" "), &case_id, &tail)) return;
    for (uint32_t index = 0; index < cases->count; index++) {
        if (core_str_eq(cases->case_id[index], case_id)) return;
    }
    if (cases->count < 64u) cases->case_id[cases->count] = case_id;
    cases->count++;
}

static void leads_in(core_str_t text, lead_cases *cases) {
    core_str_t line;
    core_str_t rest = text;
    while (rest.len > 0) {
        if (!core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
            line = rest;
            rest.len = 0;
        }
        if (core_str_starts_with(line, core_str_from_cstr("case ")) && core_str_find(line, core_str_from_cstr(" lead CU")) != CORE_NPOS) {
            note_case(cases, line);
        }
    }
}

static void t_lead_entries_in_the_trial_name_at_most_five_cases(ctest_t *test) {
    const accepted_file files[] = {
        {parity_accepted_bank, parity_accepted_bank_len},
        {parity_accepted_books, parity_accepted_books_len},
        {parity_accepted_calendar, parity_accepted_calendar_len},
        {parity_accepted_cash, parity_accepted_cash_len},
        {parity_accepted_d1, parity_accepted_d1_len},
        {parity_accepted_feedback, parity_accepted_feedback_len},
        {parity_accepted_icash, parity_accepted_icash_len},
        {parity_accepted_invoices, parity_accepted_invoices_len},
        {parity_accepted_money, parity_accepted_money_len},
        {parity_accepted_monthend, parity_accepted_monthend_len},
        {parity_accepted_notifications, parity_accepted_notifications_len},
        {parity_accepted_people, parity_accepted_people_len},
        {parity_accepted_reservations, parity_accepted_reservations_len},
        {parity_accepted_sync, parity_accepted_sync_len},
        {parity_accepted_viva, parity_accepted_viva_len},
    };
    static lead_cases cases;
    cases.count = 0;
    for (size_t index = 0; index < sizeof files / sizeof files[0]; index++) {
        leads_in((core_str_t){(const char *)files[index].bytes, files[index].length}, &cases);
    }
    CHECK(test, cases.count <= 5u);
}

static void t_lead_entries_are_counted_by_case(ctest_t *test) {
    static lead_cases cases;
    cases.count = 0;
    leads_in(core_str_from_cstr("case a step 2 lead CU10 cause\nold 2\nnew 3\ncase a step 4 lead CU10 cause\n# lead CU8\ncase b dump x\n"), &cases);
    CHECK_EQ_U64(test, cases.count, 1);
    leads_in(core_str_from_cstr("case c dump x lead CU8 cause\n"), &cases);
    CHECK_EQ_U64(test, cases.count, 2);
}

CTEST_SUITE("accepted", {"lead_entries_in_the_trial_name_at_most_five_cases", t_lead_entries_in_the_trial_name_at_most_five_cases},
            {"lead_entries_are_counted_by_case", t_lead_entries_are_counted_by_case})
