#include "tools/parity/cases/notifications/ntcase_cases.h"

#include <string.h>

#include "tools/parity/cases/notifications/case_args_list.h"
#include "tools/parity/cases/notifications/case_args_mark.h"
#include "tools/parity/cases/notifications/case_day_of_ticks.h"
#include "tools/parity/cases/notifications/case_labour_finding_listed.h"
#include "tools/parity/cases/notifications/case_lines_hex.h"
#include "tools/parity/cases/notifications/case_lines_kinds.h"
#include "tools/parity/cases/notifications/case_lines_subjects.h"
#include "tools/parity/cases/notifications/case_list_examples.h"
#include "tools/parity/cases/notifications/case_list_offsets_and_dates.h"
#include "tools/parity/cases/notifications/case_mark_done_examples.h"
#include "tools/parity/cases/notifications/case_mark_long_note.h"
#include "tools/parity/cases/notifications/case_mark_plain.h"
#include "tools/parity/cases/notifications/case_notes_unreachable.h"
#include "tools/parity/cases/notifications/case_nothing_raised_yet.h"
#include "tools/parity/cases/notifications/case_paging.h"
#include "tools/parity/cases/notifications/case_raise_in_the_write_second.h"
#include "tools/parity/cases/notifications/case_tools_and_initialize.h"

const ntcase_def ntcase_cases[] = {
    {"empty", NTCASE_EMPTY, NTCASE_FROM_FILE, NTCASE_COMPARE_STEPS,
     ntcase_case_notes_unreachable, &ntcase_case_notes_unreachable_len, NULL, "-empty"},
    {"empty", NTCASE_EMPTY, NTCASE_FROM_FILE, NTCASE_COMPARE_STEPS,
     ntcase_case_nothing_raised_yet, &ntcase_case_nothing_raised_yet_len, NULL, "-empty"},
    {"empty", NTCASE_EMPTY, NTCASE_FROM_FILE, NTCASE_COMPARE_TOOLS_LIST,
     ntcase_case_tools_and_initialize, &ntcase_case_tools_and_initialize_len, NULL, "-lists"},
    {"sweep_empty", NTCASE_EMPTY, NTCASE_FROM_SWEEP, NTCASE_COMPARE_STEPS,
     NULL, NULL, "notifications.list", "-empty"},
    {"sweep_empty", NTCASE_EMPTY, NTCASE_FROM_SWEEP, NTCASE_COMPARE_STEPS,
     NULL, NULL, "notifications.mark_done", "-empty"},
    {"sweep_typical", NTCASE_TYPICAL, NTCASE_FROM_SWEEP, NTCASE_COMPARE_STEPS,
     NULL, NULL, "notifications.list", "-typical"},
    {"sweep_typical", NTCASE_TYPICAL, NTCASE_FROM_SWEEP, NTCASE_COMPARE_STEPS,
     NULL, NULL, "notifications.mark_done", "-typical"},
    {"sweep_story", NTCASE_STORY, NTCASE_FROM_SWEEP, NTCASE_COMPARE_STEPS,
     NULL, NULL, "notifications.list", "-story"},
    {"sweep_story", NTCASE_STORY, NTCASE_FROM_SWEEP, NTCASE_COMPARE_STEPS,
     NULL, NULL, "notifications.mark_done", "-story"},
    {"sweep_full", NTCASE_FULL, NTCASE_FROM_SWEEP, NTCASE_COMPARE_STEPS,
     NULL, NULL, "notifications.list", "-full"},
    {"sweep_full", NTCASE_FULL, NTCASE_FROM_SWEEP, NTCASE_COMPARE_STEPS,
     NULL, NULL, "notifications.mark_done", "-full"},
    {"story_lists", NTCASE_STORY, NTCASE_FROM_FILE, NTCASE_COMPARE_STEPS,
     ntcase_case_list_examples, &ntcase_case_list_examples_len, NULL, "-story"},
    {"story_lists", NTCASE_STORY, NTCASE_FROM_FILE, NTCASE_COMPARE_STEPS,
     ntcase_case_lines_subjects, &ntcase_case_lines_subjects_len, NULL, "-story"},
    {"story_lists", NTCASE_STORY, NTCASE_FROM_FILE, NTCASE_COMPARE_STEPS,
     ntcase_case_lines_hex, &ntcase_case_lines_hex_len, NULL, "-story"},
    {"story_lists", NTCASE_STORY, NTCASE_FROM_FILE, NTCASE_COMPARE_STEPS,
     ntcase_case_lines_kinds, &ntcase_case_lines_kinds_len, NULL, "-story"},
    {"story_lists", NTCASE_STORY, NTCASE_FROM_FILE, NTCASE_COMPARE_STEPS,
     ntcase_case_list_offsets_and_dates, &ntcase_case_list_offsets_and_dates_len, NULL, "-story"},
    {"story_marks", NTCASE_STORY, NTCASE_FROM_FILE, NTCASE_COMPARE_STEPS,
     ntcase_case_mark_done_examples, &ntcase_case_mark_done_examples_len, NULL, "-story"},
    {"story_marks", NTCASE_STORY, NTCASE_FROM_FILE, NTCASE_COMPARE_STEPS,
     ntcase_case_mark_plain, &ntcase_case_mark_plain_len, NULL, "-story"},
    {"story_marks", NTCASE_STORY, NTCASE_FROM_FILE, NTCASE_COMPARE_STEPS,
     ntcase_case_mark_long_note, &ntcase_case_mark_long_note_len, NULL, "-story"},
    {"story_args", NTCASE_STORY, NTCASE_FROM_FILE, NTCASE_COMPARE_STEPS,
     ntcase_case_args_list, &ntcase_case_args_list_len, NULL, "-story"},
    {"story_args", NTCASE_STORY, NTCASE_FROM_FILE, NTCASE_COMPARE_STEPS,
     ntcase_case_args_mark, &ntcase_case_args_mark_len, NULL, "-story"},
    {"many", NTCASE_MANY, NTCASE_FROM_FILE, NTCASE_COMPARE_STEPS,
     ntcase_case_paging, &ntcase_case_paging_len, NULL, "-many"},
    {"labour", NTCASE_TYPICAL, NTCASE_FROM_FILE, NTCASE_COMPARE_STEPS,
     ntcase_case_labour_finding_listed, &ntcase_case_labour_finding_listed_len, NULL, "-typical"},
    {"day", NTCASE_STORY, NTCASE_FROM_FILE, NTCASE_COMPARE_STEPS,
     ntcase_case_day_of_ticks, &ntcase_case_day_of_ticks_len, NULL, "-story"},
    {"held", NTCASE_TYPICAL, NTCASE_FROM_FILE, NTCASE_COMPARE_STEPS,
     ntcase_case_raise_in_the_write_second, &ntcase_case_raise_in_the_write_second_len, NULL, "-typical"},
};

const size_t ntcase_case_count = sizeof ntcase_cases / sizeof ntcase_cases[0];

static const char *const group_names[] = {
    "empty",
    "sweep_empty",
    "sweep_typical",
    "sweep_story",
    "sweep_full",
    "story_lists",
    "story_marks",
    "story_args",
    "many",
    "labour",
    "day",
    "held",
};

bool ntcase_has_group(const char *group) {
    for (size_t index = 0; index < sizeof group_names / sizeof group_names[0]; index++) {
        if (strcmp(group_names[index], group) == 0) {
            return true;
        }
    }
    return false;
}
