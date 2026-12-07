#include "tools/parity/cases/invoices/ivcase_cases.h"

#include <string.h>

#include "tools/parity/cases/invoices/case_amount_texts.h"
#include "tools/parity/cases/invoices/case_args_file.h"
#include "tools/parity/cases/invoices/case_args_other.h"
#include "tools/parity/cases/invoices/case_args_reading.h"
#include "tools/parity/cases/invoices/case_args_values.h"
#include "tools/parity/cases/invoices/case_cash_candidates.h"
#include "tools/parity/cases/invoices/case_cash_warned.h"
#include "tools/parity/cases/invoices/case_check_lines.h"
#include "tools/parity/cases/invoices/case_codes_normalised.h"
#include "tools/parity/cases/invoices/case_credit_note.h"
#include "tools/parity/cases/invoices/case_cyrillic_path.h"
#include "tools/parity/cases/invoices/case_due_texts.h"
#include "tools/parity/cases/invoices/case_duplicates.h"
#include "tools/parity/cases/invoices/case_empty_clears.h"
#include "tools/parity/cases/invoices/case_example_reading.h"
#include "tools/parity/cases/invoices/case_example_story.h"
#include "tools/parity/cases/invoices/case_example_submit.h"
#include "tools/parity/cases/invoices/case_flags_and_notes.h"
#include "tools/parity/cases/invoices/case_header_filter.h"
#include "tools/parity/cases/invoices/case_known_checksum.h"
#include "tools/parity/cases/invoices/case_live_refuses.h"
#include "tools/parity/cases/invoices/case_locked_by_request.h"
#include "tools/parity/cases/invoices/case_mark_once.h"
#include "tools/parity/cases/invoices/case_marked_again.h"
#include "tools/parity/cases/invoices/case_marked_note.h"
#include "tools/parity/cases/invoices/case_md5_two_lines.h"
#include "tools/parity/cases/invoices/case_mime_kinds.h"
#include "tools/parity/cases/invoices/case_new_copy_named.h"
#include "tools/parity/cases/invoices/case_notes_unreachable.h"
#include "tools/parity/cases/invoices/case_nothing_filed_yet.h"
#include "tools/parity/cases/invoices/case_outcomes.h"
#include "tools/parity/cases/invoices/case_overdue_raises.h"
#include "tools/parity/cases/invoices/case_paid_totals.h"
#include "tools/parity/cases/invoices/case_person_decisions.h"
#include "tools/parity/cases/invoices/case_raise_in_the_write_second.h"
#include "tools/parity/cases/invoices/case_request_statuses.h"
#include "tools/parity/cases/invoices/case_request_unlink.h"
#include "tools/parity/cases/invoices/case_same_twice.h"
#include "tools/parity/cases/invoices/case_same_values.h"
#include "tools/parity/cases/invoices/case_thirty_groups.h"
#include "tools/parity/cases/invoices/case_tools_and_initialize.h"
#include "tools/parity/cases/invoices/case_totals_cut.h"
#include "tools/parity/cases/invoices/case_unpayable.h"
#include "tools/parity/cases/invoices/case_voided_cash_link.h"
#include "tools/parity/cases/invoices/case_waiting_cut.h"
#include "tools/parity/cases/invoices/case_waiting_unreadable.h"

const ivcase_def ivcase_cases[] = {
    {"empty", IVCASE_EMPTY, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_notes_unreachable, &ivcase_case_notes_unreachable_len, NULL, "-empty"},
    {"empty", IVCASE_EMPTY, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_nothing_filed_yet, &ivcase_case_nothing_filed_yet_len, NULL, "-empty"},
    {"empty", IVCASE_EMPTY, IVCASE_FROM_FILE, IVCASE_COMPARE_TOOLS_LIST,
     ivcase_case_tools_and_initialize, &ivcase_case_tools_and_initialize_len, NULL, "-lists"},
    {"sweep_empty", IVCASE_EMPTY, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.submit_file", "-empty"},
    {"sweep_empty", IVCASE_EMPTY, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.list_files", "-empty"},
    {"sweep_empty", IVCASE_EMPTY, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.submit_reading", "-empty"},
    {"sweep_empty", IVCASE_EMPTY, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.list", "-empty"},
    {"sweep_empty", IVCASE_EMPTY, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.get", "-empty"},
    {"sweep_empty", IVCASE_EMPTY, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.correct", "-empty"},
    {"sweep_empty", IVCASE_EMPTY, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.link_payment", "-empty"},
    {"sweep_empty", IVCASE_EMPTY, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.unlink_payment", "-empty"},
    {"sweep_empty", IVCASE_EMPTY, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.mark_not_invoice", "-empty"},
    {"sweep_typical", IVCASE_TYPICAL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.submit_file", "-typical"},
    {"sweep_typical", IVCASE_TYPICAL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.list_files", "-typical"},
    {"sweep_typical", IVCASE_TYPICAL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.submit_reading", "-typical"},
    {"sweep_typical", IVCASE_TYPICAL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.list", "-typical"},
    {"sweep_typical", IVCASE_TYPICAL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.get", "-typical"},
    {"sweep_typical", IVCASE_TYPICAL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.correct", "-typical"},
    {"sweep_typical", IVCASE_TYPICAL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.link_payment", "-typical"},
    {"sweep_typical", IVCASE_TYPICAL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.unlink_payment", "-typical"},
    {"sweep_typical", IVCASE_TYPICAL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.mark_not_invoice", "-typical"},
    {"sweep_full_a", IVCASE_FULL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.submit_file", "-full"},
    {"sweep_full_b", IVCASE_FULL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.list_files", "-full"},
    {"sweep_full_c", IVCASE_FULL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.submit_reading", "-full"},
    {"sweep_full_d", IVCASE_FULL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.list", "-full"},
    {"sweep_full_e", IVCASE_FULL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.get", "-full"},
    {"sweep_full_f", IVCASE_FULL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.correct", "-full"},
    {"sweep_full_g", IVCASE_FULL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.link_payment", "-full"},
    {"sweep_full_h", IVCASE_FULL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.unlink_payment", "-full"},
    {"sweep_full_i", IVCASE_FULL, IVCASE_FROM_SWEEP, IVCASE_COMPARE_STEPS,
     NULL, NULL, "invoices.mark_not_invoice", "-full"},
    {"args", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_args_file, &ivcase_case_args_file_len, NULL, "-typical"},
    {"args", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_args_reading, &ivcase_case_args_reading_len, NULL, "-typical"},
    {"args", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_args_other, &ivcase_case_args_other_len, NULL, "-typical"},
    {"args", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_args_values, &ivcase_case_args_values_len, NULL, "-typical"},
    {"files", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_known_checksum, &ivcase_case_known_checksum_len, NULL, "-typical"},
    {"files", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_new_copy_named, &ivcase_case_new_copy_named_len, NULL, "-typical"},
    {"files", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_mime_kinds, &ivcase_case_mime_kinds_len, NULL, "-typical"},
    {"files", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_cyrillic_path, &ivcase_case_cyrillic_path_len, NULL, "-typical"},
    {"files", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_waiting_unreadable, &ivcase_case_waiting_unreadable_len, NULL, "-typical"},
    {"readings", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_codes_normalised, &ivcase_case_codes_normalised_len, NULL, "-typical"},
    {"readings", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_outcomes, &ivcase_case_outcomes_len, NULL, "-typical"},
    {"readings", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_same_twice, &ivcase_case_same_twice_len, NULL, "-typical"},
    {"readings", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_check_lines, &ivcase_case_check_lines_len, NULL, "-typical"},
    {"readings", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_person_decisions, &ivcase_case_person_decisions_len, NULL, "-typical"},
    {"readings", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_amount_texts, &ivcase_case_amount_texts_len, NULL, "-typical"},
    {"corrections", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_marked_again, &ivcase_case_marked_again_len, NULL, "-typical"},
    {"corrections", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_same_values, &ivcase_case_same_values_len, NULL, "-typical"},
    {"corrections", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_empty_clears, &ivcase_case_empty_clears_len, NULL, "-typical"},
    {"corrections", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_locked_by_request, &ivcase_case_locked_by_request_len, NULL, "-typical"},
    {"links", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_cash_warned, &ivcase_case_cash_warned_len, NULL, "-typical"},
    {"links", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_live_refuses, &ivcase_case_live_refuses_len, NULL, "-typical"},
    {"links", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_unpayable, &ivcase_case_unpayable_len, NULL, "-typical"},
    {"links", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_mark_once, &ivcase_case_mark_once_len, NULL, "-typical"},
    {"gets", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_md5_two_lines, &ivcase_case_md5_two_lines_len, NULL, "-typical"},
    {"gets", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_request_statuses, &ivcase_case_request_statuses_len, NULL, "-typical"},
    {"gets", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_voided_cash_link, &ivcase_case_voided_cash_link_len, NULL, "-typical"},
    {"gets", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_flags_and_notes, &ivcase_case_flags_and_notes_len, NULL, "-typical"},
    {"gets", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_marked_note, &ivcase_case_marked_note_len, NULL, "-typical"},
    {"gets", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_cash_candidates, &ivcase_case_cash_candidates_len, NULL, "-typical"},
    {"gets", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_due_texts, &ivcase_case_due_texts_len, NULL, "-typical"},
    {"lists", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_header_filter, &ivcase_case_header_filter_len, NULL, "-typical"},
    {"lists", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_paid_totals, &ivcase_case_paid_totals_len, NULL, "-typical"},
    {"lists", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_credit_note, &ivcase_case_credit_note_len, NULL, "-typical"},
    {"lists", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_duplicates, &ivcase_case_duplicates_len, NULL, "-typical"},
    {"lists", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_thirty_groups, &ivcase_case_thirty_groups_len, NULL, "-typical"},
    {"examples", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_example_submit, &ivcase_case_example_submit_len, NULL, "-typical"},
    {"examples", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_example_reading, &ivcase_case_example_reading_len, NULL, "-typical"},
    {"examples", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_example_story, &ivcase_case_example_story_len, NULL, "-typical"},
    {"budget", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_waiting_cut, &ivcase_case_waiting_cut_len, NULL, "-typical"},
    {"budget", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_totals_cut, &ivcase_case_totals_cut_len, NULL, "-typical"},
    {"watch", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_overdue_raises, &ivcase_case_overdue_raises_len, NULL, "-typical"},
    {"held", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_raise_in_the_write_second, &ivcase_case_raise_in_the_write_second_len, NULL, "-typical"},
    {"held_text", IVCASE_TYPICAL, IVCASE_FROM_FILE, IVCASE_COMPARE_STEPS,
     ivcase_case_request_unlink, &ivcase_case_request_unlink_len, NULL, "-typical"},
};

const size_t ivcase_case_count = sizeof ivcase_cases / sizeof ivcase_cases[0];

static const char *const group_names[] = {
    "empty",
    "sweep_empty",
    "sweep_typical",
    "sweep_full_a",
    "sweep_full_b",
    "sweep_full_c",
    "sweep_full_d",
    "sweep_full_e",
    "sweep_full_f",
    "sweep_full_g",
    "sweep_full_h",
    "sweep_full_i",
    "args",
    "files",
    "readings",
    "corrections",
    "links",
    "gets",
    "lists",
    "examples",
    "budget",
    "watch",
    "held",
    "held_text",
};

bool ivcase_has_group(const char *group) {
    for (size_t index = 0; index < sizeof group_names / sizeof group_names[0]; index++) {
        if (strcmp(group_names[index], group) == 0) {
            return true;
        }
    }
    return false;
}
