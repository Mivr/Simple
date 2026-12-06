#include "tools/parity/cases/feedback/fbcase_cases.h"

#include <string.h>

#include "tools/parity/cases/feedback/case_args_before_signed_in.h"
#include "tools/parity/cases/feedback/case_args_edit_comment_withdraw.h"
#include "tools/parity/cases/feedback/case_args_ids.h"
#include "tools/parity/cases/feedback/case_args_list_filters.h"
#include "tools/parity/cases/feedback/case_args_object_required.h"
#include "tools/parity/cases/feedback/case_args_status.h"
#include "tools/parity/cases/feedback/case_args_text_order.h"
#include "tools/parity/cases/feedback/case_args_unknown_argument.h"
#include "tools/parity/cases/feedback/case_create_body_limit.h"
#include "tools/parity/cases/feedback/case_create_cyrillic_multi_part.h"
#include "tools/parity/cases/feedback/case_create_feature_and_bug.h"
#include "tools/parity/cases/feedback/case_create_full_list.h"
#include "tools/parity/cases/feedback/case_create_no_person.h"
#include "tools/parity/cases/feedback/case_create_title_limits.h"
#include "tools/parity/cases/feedback/case_create_trimmed_text.h"
#include "tools/parity/cases/feedback/case_get_bug_story.h"
#include "tools/parity/cases/feedback/case_get_comment_pages.h"
#include "tools/parity/cases/feedback/case_get_duplicate.h"
#include "tools/parity/cases/feedback/case_get_feature_story.h"
#include "tools/parity/cases/feedback/case_get_history_twenty.h"
#include "tools/parity/cases/feedback/case_get_incomplete_texts.h"
#include "tools/parity/cases/feedback/case_get_largest_request.h"
#include "tools/parity/cases/feedback/case_get_quiet_request.h"
#include "tools/parity/cases/feedback/case_get_summer_time.h"
#include "tools/parity/cases/feedback/case_list_duplicate_and_largest.h"
#include "tools/parity/cases/feedback/case_list_empty_and_singular.h"
#include "tools/parity/cases/feedback/case_list_one_more.h"
#include "tools/parity/cases/feedback/case_list_order_and_comments.h"
#include "tools/parity/cases/feedback/case_list_pages.h"
#include "tools/parity/cases/feedback/case_list_seven_days.h"
#include "tools/parity/cases/feedback/case_list_status_filters.h"
#include "tools/parity/cases/feedback/case_list_unnamed_person.h"
#include "tools/parity/cases/feedback/case_notes_unreachable.h"
#include "tools/parity/cases/feedback/case_status_duplicates.h"
#include "tools/parity/cases/feedback/case_status_every_move.h"
#include "tools/parity/cases/feedback/case_status_every_set_again.h"
#include "tools/parity/cases/feedback/case_status_notes.h"
#include "tools/parity/cases/feedback/case_status_withdraw.h"
#include "tools/parity/cases/feedback/case_status_withdraw_each.h"
#include "tools/parity/cases/feedback/case_tools_and_initialize.h"
#include "tools/parity/cases/feedback/case_write_comment_any_status.h"
#include "tools/parity/cases/feedback/case_write_comment_failures.h"
#include "tools/parity/cases/feedback/case_write_comments.h"
#include "tools/parity/cases/feedback/case_write_cyrillic_comment.h"
#include "tools/parity/cases/feedback/case_write_edit_keeps_order.h"
#include "tools/parity/cases/feedback/case_write_edit_limits.h"
#include "tools/parity/cases/feedback/case_write_edit_refused.h"
#include "tools/parity/cases/feedback/case_write_edit_title_and_body.h"

const fbcase_def fbcase_cases[] = {
    {"empty", FBCASE_EMPTY, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_notes_unreachable, &fbcase_case_notes_unreachable_len, NULL, "-empty"},
    {"empty", FBCASE_EMPTY, FBCASE_FROM_FILE, FBCASE_COMPARE_TOOLS_LIST,
     fbcase_case_tools_and_initialize, &fbcase_case_tools_and_initialize_len, NULL, "-empty"},
    {"sweep_empty", FBCASE_EMPTY, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.request", "-empty"},
    {"sweep_empty", FBCASE_EMPTY, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.report", "-empty"},
    {"sweep_empty", FBCASE_EMPTY, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.list", "-empty"},
    {"sweep_empty", FBCASE_EMPTY, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.get", "-empty"},
    {"sweep_empty", FBCASE_EMPTY, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.comment", "-empty"},
    {"sweep_empty", FBCASE_EMPTY, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.edit", "-empty"},
    {"sweep_empty", FBCASE_EMPTY, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.withdraw", "-empty"},
    {"sweep_empty", FBCASE_EMPTY, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.set_status", "-empty"},
    {"sweep_typical", FBCASE_TYPICAL, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.request", "-typical"},
    {"sweep_typical", FBCASE_TYPICAL, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.report", "-typical"},
    {"sweep_typical", FBCASE_TYPICAL, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.list", "-typical"},
    {"sweep_typical", FBCASE_TYPICAL, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.get", "-typical"},
    {"sweep_typical", FBCASE_TYPICAL, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.comment", "-typical"},
    {"sweep_typical", FBCASE_TYPICAL, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.edit", "-typical"},
    {"sweep_typical", FBCASE_TYPICAL, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.withdraw", "-typical"},
    {"sweep_typical", FBCASE_TYPICAL, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.set_status", "-typical"},
    {"args", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_args_before_signed_in, &fbcase_case_args_before_signed_in_len, NULL, "-typical"},
    {"args", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_args_edit_comment_withdraw, &fbcase_case_args_edit_comment_withdraw_len, NULL, "-typical"},
    {"args", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_args_ids, &fbcase_case_args_ids_len, NULL, "-typical"},
    {"args", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_args_list_filters, &fbcase_case_args_list_filters_len, NULL, "-typical"},
    {"args", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_args_object_required, &fbcase_case_args_object_required_len, NULL, "-typical"},
    {"args", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_args_status, &fbcase_case_args_status_len, NULL, "-typical"},
    {"args", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_args_text_order, &fbcase_case_args_text_order_len, NULL, "-typical"},
    {"args", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_args_unknown_argument, &fbcase_case_args_unknown_argument_len, NULL, "-typical"},
    {"create", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_create_body_limit, &fbcase_case_create_body_limit_len, NULL, "-typical"},
    {"create", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_create_cyrillic_multi_part, &fbcase_case_create_cyrillic_multi_part_len, NULL, "-typical"},
    {"create", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_create_feature_and_bug, &fbcase_case_create_feature_and_bug_len, NULL, "-typical"},
    {"create", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_create_no_person, &fbcase_case_create_no_person_len, NULL, "-typical"},
    {"create", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_create_title_limits, &fbcase_case_create_title_limits_len, NULL, "-typical"},
    {"create", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_create_trimmed_text, &fbcase_case_create_trimmed_text_len, NULL, "-typical"},
    {"capacity", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_create_full_list, &fbcase_case_create_full_list_len, NULL, "-typical"},
    {"list", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_list_duplicate_and_largest, &fbcase_case_list_duplicate_and_largest_len, NULL, "-typical"},
    {"list", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_list_empty_and_singular, &fbcase_case_list_empty_and_singular_len, NULL, "-typical"},
    {"list", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_list_one_more, &fbcase_case_list_one_more_len, NULL, "-typical"},
    {"list", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_list_order_and_comments, &fbcase_case_list_order_and_comments_len, NULL, "-typical"},
    {"list", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_list_pages, &fbcase_case_list_pages_len, NULL, "-typical"},
    {"list", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_list_seven_days, &fbcase_case_list_seven_days_len, NULL, "-typical"},
    {"list", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_list_status_filters, &fbcase_case_list_status_filters_len, NULL, "-typical"},
    {"list", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_list_unnamed_person, &fbcase_case_list_unnamed_person_len, NULL, "-typical"},
    {"get", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_get_bug_story, &fbcase_case_get_bug_story_len, NULL, "-typical"},
    {"get", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_get_comment_pages, &fbcase_case_get_comment_pages_len, NULL, "-typical"},
    {"get", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_get_duplicate, &fbcase_case_get_duplicate_len, NULL, "-typical"},
    {"get", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_get_feature_story, &fbcase_case_get_feature_story_len, NULL, "-typical"},
    {"get", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_get_history_twenty, &fbcase_case_get_history_twenty_len, NULL, "-typical"},
    {"get", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_get_incomplete_texts, &fbcase_case_get_incomplete_texts_len, NULL, "-typical"},
    {"get", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_get_largest_request, &fbcase_case_get_largest_request_len, NULL, "-typical"},
    {"get", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_get_quiet_request, &fbcase_case_get_quiet_request_len, NULL, "-typical"},
    {"get", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_get_summer_time, &fbcase_case_get_summer_time_len, NULL, "-typical"},
    {"status", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_status_duplicates, &fbcase_case_status_duplicates_len, NULL, "-typical"},
    {"status", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_status_every_move, &fbcase_case_status_every_move_len, NULL, "-typical"},
    {"status", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_status_every_set_again, &fbcase_case_status_every_set_again_len, NULL, "-typical"},
    {"status", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_status_notes, &fbcase_case_status_notes_len, NULL, "-typical"},
    {"status", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_status_withdraw, &fbcase_case_status_withdraw_len, NULL, "-typical"},
    {"status", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_status_withdraw_each, &fbcase_case_status_withdraw_each_len, NULL, "-typical"},
    {"write", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_write_comment_any_status, &fbcase_case_write_comment_any_status_len, NULL, "-typical"},
    {"write", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_write_comment_failures, &fbcase_case_write_comment_failures_len, NULL, "-typical"},
    {"write", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_write_comments, &fbcase_case_write_comments_len, NULL, "-typical"},
    {"write", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_write_cyrillic_comment, &fbcase_case_write_cyrillic_comment_len, NULL, "-typical"},
    {"write", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_write_edit_keeps_order, &fbcase_case_write_edit_keeps_order_len, NULL, "-typical"},
    {"write", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_write_edit_limits, &fbcase_case_write_edit_limits_len, NULL, "-typical"},
    {"write", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_write_edit_refused, &fbcase_case_write_edit_refused_len, NULL, "-typical"},
    {"write", FBCASE_TYPICAL, FBCASE_FROM_FILE, FBCASE_COMPARE_STEPS,
     fbcase_case_write_edit_title_and_body, &fbcase_case_write_edit_title_and_body_len, NULL, "-typical"},
    {"sweep_full_a", FBCASE_FULL, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.request", "-full"},
    {"sweep_full_a", FBCASE_FULL, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.report", "-full"},
    {"sweep_full_b", FBCASE_FULL, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.list", "-full"},
    {"sweep_full_b", FBCASE_FULL, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.get", "-full"},
    {"sweep_full_c", FBCASE_FULL, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.comment", "-full"},
    {"sweep_full_c", FBCASE_FULL, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.edit", "-full"},
    {"sweep_full_d", FBCASE_FULL, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.withdraw", "-full"},
    {"sweep_full_d", FBCASE_FULL, FBCASE_FROM_SWEEP, FBCASE_COMPARE_STEPS,
     NULL, NULL, "feedback.set_status", "-full"},
};

const size_t fbcase_case_count = sizeof fbcase_cases / sizeof fbcase_cases[0];

static const char *const group_names[] = {
    "empty",
    "sweep_empty",
    "sweep_typical",
    "args",
    "create",
    "capacity",
    "list",
    "get",
    "status",
    "write",
    "sweep_full_a",
    "sweep_full_b",
    "sweep_full_c",
    "sweep_full_d",
};

bool fbcase_has_group(const char *group) {
    for (size_t index = 0; index < sizeof group_names / sizeof group_names[0]; index++) {
        if (strcmp(group_names[index], group) == 0) {
            return true;
        }
    }
    return false;
}
