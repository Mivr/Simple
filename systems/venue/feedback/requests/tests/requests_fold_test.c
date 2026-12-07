#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/requests/tests/requests_bench.h"

static requests_book before;

static bool start(void) {
    return requests_bench_open() && bench_seed_request(BENCH_MIRA, FEEDBACK_KIND_BUG, "Lamps", "Dim.") == 1;
}

static bool unchanged_by(const bench_message *message, uint32_t unapplied) {
    memcpy(&before, requests_bench_book(), sizeof before);
    before.n_unapplied += unapplied;
    if (!requests_bench_fold_stored(message)) return false;
    return memcmp(&before, requests_bench_book(), sizeof before) == 0;
}

static void t_opened_creates_a_new_entry_and_stores_its_texts(ctest_t *test) {
    const requests_entry *entry;
    CHECK(test, start());
    entry = requests_get(requests_bench_book(), 1);
    CHECK_EQ_U64(test, requests_bench_book()->n_requests, 1);
    CHECK_EQ_I64(test, entry->created_utc, BENCH_NOW);
    CHECK_EQ_I64(test, entry->changed_utc, BENCH_NOW);
    CHECK_EQ_I64(test, entry->edited_utc, 0);
    CHECK_EQ_U64(test, entry->author, BENCH_MIRA);
    CHECK_EQ_U64(test, entry->changed_by, BENCH_MIRA);
    CHECK_EQ_U64(test, entry->kind, FEEDBACK_KIND_BUG);
    CHECK_EQ_U64(test, entry->status, FEEDBACK_STATUS_NEW);
    CHECK_EQ_U64(test, entry->prev_status, 0);
    CHECK_EQ_U64(test, entry->title_len, 5);
    CHECK_EQ_U64(test, entry->body_len, 4);
    CHECK_EQ_U64(test, requests_bench_book()->n_changes, 0);
}

static void t_opened_out_of_sequence_is_ignored(ctest_t *test) {
    feedback_opened again = {.request = 1, .author = BENCH_TEO, .title_bytes = 2, .kind = 1};
    feedback_opened skipped = {.request = 3, .author = BENCH_TEO, .title_bytes = 2, .kind = 1};
    bench_message first = {FEEDBACK_OPENED, &again, sizeof again, {"ab", 2}, {NULL, 0}};
    bench_message second = {FEEDBACK_OPENED, &skipped, sizeof skipped, {"ab", 2}, {NULL, 0}};
    CHECK(test, start());
    CHECK(test, unchanged_by(&first, 1));
    CHECK(test, unchanged_by(&second, 1));
}

static void t_opened_on_a_full_list_is_ignored(ctest_t *test) {
    feedback_opened next = {.request = FEEDBACK_CAP + 1u, .author = BENCH_TEO, .title_bytes = 2, .kind = 1};
    bench_message message = {FEEDBACK_OPENED, &next, sizeof next, {"ab", 2}, {NULL, 0}};
    CHECK(test, requests_bench_open());
    memcpy(bench_image(), requests_bench_book(), sizeof *requests_bench_book());
    bench_image()->n_requests = FEEDBACK_CAP;
    CHECK(test, bench_preset_image());
    CHECK(test, unchanged_by(&message, 1));
}

static void t_a_missing_mark_keeps_the_text_marked_incomplete(ctest_t *test) {
    feedback_opened opened = {.request = 1, .author = BENCH_MIRA, .title_bytes = 3, .body_bytes = 2, .kind = 1,
                              .missing = FEEDBACK_MISSING_ALL};
    bench_message message = {FEEDBACK_OPENED, &opened, sizeof opened, {"Lam", 3}, {"Di", 2}};
    CHECK(test, requests_bench_open());
    CHECK(test, requests_bench_fold_stored(&message));
    CHECK(test, !requests_title_complete(requests_bench_book(), 1));
    CHECK(test, !requests_body_complete(requests_bench_book(), 1));
    CHECK_EQ_U64(test, requests_title(requests_bench_book(), 1).len, 0);
    CHECK_EQ_U64(test, requests_bench_book()->request[0].title_len, 3);
    CHECK_EQ_U64(test, requests_bench_book()->request[0].body_len, 2);
}

static void t_edited_marks_the_entry_and_resets_only_edited_texts(ctest_t *test) {
    bench_edit body = {BENCH_MIRA, 1, FEEDBACK_EDITS_BODY, NULL, "Longer."};
    bench_edit title = {BENCH_MIRA, 1, FEEDBACK_EDITS_TITLE, "Lam", NULL};
    CHECK(test, start());
    bench_set_time(bench_seconds(BENCH_NOW + 9));
    CHECK(test, bench_seed_edit(&body));
    CHECK_EQ_I64(test, requests_bench_book()->request[0].edited_utc, BENCH_NOW + 9);
    CHECK(test, requests_title_complete(requests_bench_book(), 1));
    CHECK(test, requests_bench_text_is(requests_body(requests_bench_book(), 1), "Longer."));
    CHECK(test, bench_seed_edit(&title));
    CHECK(test, requests_bench_text_is(requests_title(requests_bench_book(), 1), "Lam"));
    CHECK(test, requests_bench_text_is(requests_body(requests_bench_book(), 1), "Longer."));
}

static void t_edited_appends_an_edit_entry_to_the_history(ctest_t *test) {
    bench_edit change = {BENCH_MIRA, 1, FEEDBACK_EDITS_ALL, "Abc", "De"};
    const requests_change *entry = &requests_bench_book()->change[0];
    CHECK(test, start());
    CHECK(test, bench_seed_edit(&change));
    CHECK_EQ_U64(test, requests_bench_book()->n_changes, 1);
    CHECK_EQ_I64(test, entry->time_utc, BENCH_NOW);
    CHECK_EQ_U64(test, entry->request, 1);
    CHECK_EQ_U64(test, entry->person, BENCH_MIRA);
    CHECK_EQ_U64(test, entry->edits, 3);
    CHECK_EQ_U64(test, entry->status, 0);
    CHECK_EQ_U64(test, entry->note_len, 0);
}

static void t_edits_of_two_bodies_keep_the_others_in_place(ctest_t *test) {
    bench_edit first = {BENCH_MIRA, 1, FEEDBACK_EDITS_BODY, NULL, "A much longer first body."};
    bench_edit last = {BENCH_MIRA, 1, FEEDBACK_EDITS_BODY, NULL, "x"};
    CHECK(test, start());
    CHECK_EQ_U64(test, bench_seed_request(BENCH_TEO, FEEDBACK_KIND_BUG, "Door", "Second body"), 2);
    CHECK_EQ_U64(test, bench_seed_request(BENCH_TEO, FEEDBACK_KIND_BUG, "Bell", "Third"), 3);
    CHECK(test, bench_seed_edit(&first));
    CHECK(test, requests_bench_text_is(requests_body(requests_bench_book(), 1), "A much longer first body."));
    CHECK(test, requests_bench_text_is(requests_body(requests_bench_book(), 2), "Second body"));
    CHECK(test, requests_bench_text_is(requests_body(requests_bench_book(), 3), "Third"));
    CHECK(test, bench_seed_edit(&last));
    CHECK(test, requests_bench_text_is(requests_body(requests_bench_book(), 2), "Second body"));
    CHECK(test, requests_bench_text_is(requests_body(requests_bench_book(), 3), "Third"));
    CHECK_EQ_U64(test, requests_bench_book()->body_used, 1 + 11 + 5);
}

static void t_status_set_moves_the_entry(ctest_t *test) {
    bench_status change = {BENCH_TEO, 1, 7, FEEDBACK_STATUS_DUPLICATE, NULL};
    const requests_entry *entry = &requests_bench_book()->request[0];
    CHECK(test, start());
    bench_set_time(bench_seconds(BENCH_NOW + 120));
    CHECK(test, bench_seed_status(&change));
    CHECK_EQ_U64(test, entry->status, FEEDBACK_STATUS_DUPLICATE);
    CHECK_EQ_U64(test, entry->prev_status, FEEDBACK_STATUS_NEW);
    CHECK_EQ_I64(test, entry->changed_utc, BENCH_NOW + 120);
    CHECK_EQ_U64(test, entry->changed_by, BENCH_TEO);
    CHECK_EQ_U64(test, entry->duplicate_of, 7);
    CHECK_EQ_I64(test, entry->created_utc, BENCH_NOW);
}

static void t_status_set_appends_a_status_entry_with_its_note(ctest_t *test) {
    bench_status change = {BENCH_TEO, 1, 0, FEEDBACK_STATUS_PLANNED, "next spring"};
    const requests_change *entry = &requests_bench_book()->change[0];
    CHECK(test, start());
    CHECK(test, bench_seed_status(&change));
    CHECK_EQ_U64(test, requests_bench_book()->n_changes, 1);
    CHECK_EQ_U64(test, entry->status, FEEDBACK_STATUS_PLANNED);
    CHECK_EQ_U64(test, entry->from_status, FEEDBACK_STATUS_NEW);
    CHECK_EQ_U64(test, entry->person, BENCH_TEO);
    CHECK_EQ_U64(test, entry->edits, 0);
    CHECK_EQ_U64(test, entry->note_len, 11);
    CHECK_EQ_MEM(test, entry->note, 11, "next spring", 11);
    CHECK_EQ_U64(test, (uint8_t)entry->note[11], 0);
}

static void t_commented_counts_on_the_request_and_adds_the_comment(ctest_t *test) {
    const requests_comment_entry *entry = &requests_bench_book()->comment[0];
    CHECK(test, start());
    bench_set_time(bench_seconds(BENCH_NOW + 180));
    CHECK_EQ_U64(test, bench_seed_comment(1, BENCH_TEO, "Agree."), 1);
    CHECK_EQ_U64(test, bench_seed_comment(1, BENCH_TEO, "Me too"), 2);
    CHECK_EQ_U64(test, requests_bench_book()->request[0].n_comments, 2);
    CHECK_EQ_I64(test, requests_bench_book()->request[0].commented_utc, BENCH_NOW + 180);
    CHECK_EQ_U64(test, requests_bench_book()->n_comments, 2);
    CHECK_EQ_I64(test, entry->created_utc, BENCH_NOW + 180);
    CHECK_EQ_U64(test, entry->request, 1);
    CHECK_EQ_U64(test, entry->author, BENCH_TEO);
    CHECK_EQ_U64(test, entry->text_len, 6);
    CHECK(test, requests_bench_text_is(requests_comment_text(requests_bench_book(), &requests_bench_book()->comment[1]), "Me too"));
}

static void t_commented_twice_or_out_of_sequence_is_ignored(ctest_t *test) {
    feedback_commented again = {.comment = 1, .request = 1, .author = BENCH_TEO, .text_bytes = 2};
    feedback_commented skipped = {.comment = 3, .request = 1, .author = BENCH_TEO, .text_bytes = 2};
    feedback_commented stranger = {.comment = 2, .request = 9, .author = BENCH_TEO, .text_bytes = 2};
    bench_message first = {FEEDBACK_COMMENTED, &again, sizeof again, {"ab", 2}, {NULL, 0}};
    bench_message second = {FEEDBACK_COMMENTED, &skipped, sizeof skipped, {"ab", 2}, {NULL, 0}};
    bench_message third = {FEEDBACK_COMMENTED, &stranger, sizeof stranger, {"ab", 2}, {NULL, 0}};
    CHECK(test, start());
    CHECK_EQ_U64(test, bench_seed_comment(1, BENCH_TEO, "First."), 1);
    CHECK(test, unchanged_by(&first, 1));
    CHECK(test, unchanged_by(&second, 1));
    CHECK(test, unchanged_by(&third, 1));
}

static void t_rejected_is_counted_and_saturates(ctest_t *test) {
    feedback_rejected rejected = {.subject = 1, .command = FEEDBACK_COMMAND_EDIT, .reason = FEEDBACK_REJECT_UNKNOWN};
    bench_message message = {FEEDBACK_REJECTED, &rejected, sizeof rejected, {NULL, 0}, {NULL, 0}};
    CHECK(test, start());
    CHECK(test, requests_bench_fold_stored(&message));
    CHECK(test, requests_bench_fold_stored(&message));
    CHECK_EQ_U64(test, requests_bench_book()->n_rejected, 2);
    memcpy(bench_image(), requests_bench_book(), sizeof *requests_bench_book());
    bench_image()->n_rejected = UINT32_MAX;
    CHECK(test, bench_preset_image());
    CHECK(test, requests_bench_fold_stored(&message));
    CHECK_EQ_U64(test, requests_bench_book()->n_rejected, UINT32_MAX);
}

static void t_facts_on_an_unknown_request_change_nothing(ctest_t *test) {
    feedback_edited edited = {.request = 2, .editor = BENCH_MIRA, .title_bytes = 3, .edits = FEEDBACK_EDITS_TITLE};
    feedback_status_set changed = {.request = 2, .changer = BENCH_TEO, .status = FEEDBACK_STATUS_DONE,
                                   .from_status = FEEDBACK_STATUS_NEW};
    bench_message edit = {FEEDBACK_EDITED, &edited, sizeof edited, {"abc", 3}, {NULL, 0}};
    bench_message status = {FEEDBACK_STATUS_SET, &changed, sizeof changed, {NULL, 0}, {NULL, 0}};
    CHECK(test, start());
    CHECK(test, unchanged_by(&edit, 1));
    CHECK(test, unchanged_by(&status, 1));
}

static void t_other_types_change_nothing(ctest_t *test) {
    feedback_open request = {.call = requests_bench_call(BENCH_TEO, 0), .kind = FEEDBACK_KIND_FEATURE, .title_bytes = 4};
    bench_message command = {FEEDBACK_OPEN, &request, sizeof request, {"Door", 4}, {NULL, 0}};
    CHECK(test, start());
    CHECK(test, unchanged_by(&command, 0));
}

static void t_a_fold_ignores_facts_it_does_not_consume(ctest_t *test) {
    feedback_answered answered = {.call = requests_bench_call(BENCH_TEO, 0), .outcome = FEEDBACK_OUTCOME_CHANGED};
    bench_message message = {FEEDBACK_ANSWERED, &answered, sizeof answered, {NULL, 0}, {NULL, 0}};
    CHECK(test, start());
    CHECK(test, unchanged_by(&message, 0));
}

CTEST_SUITE("requests_fold",
            {"opened_creates_a_new_entry_and_stores_its_texts", t_opened_creates_a_new_entry_and_stores_its_texts},
            {"opened_out_of_sequence_is_ignored", t_opened_out_of_sequence_is_ignored},
            {"opened_on_a_full_list_is_ignored", t_opened_on_a_full_list_is_ignored},
            {"a_missing_mark_keeps_the_text_marked_incomplete", t_a_missing_mark_keeps_the_text_marked_incomplete},
            {"edited_marks_the_entry_and_resets_only_edited_texts", t_edited_marks_the_entry_and_resets_only_edited_texts},
            {"edited_appends_an_edit_entry_to_the_history", t_edited_appends_an_edit_entry_to_the_history},
            {"edits_of_two_bodies_keep_the_others_in_place", t_edits_of_two_bodies_keep_the_others_in_place},
            {"status_set_moves_the_entry", t_status_set_moves_the_entry},
            {"status_set_appends_a_status_entry_with_its_note", t_status_set_appends_a_status_entry_with_its_note},
            {"commented_counts_on_the_request_and_adds_the_comment", t_commented_counts_on_the_request_and_adds_the_comment},
            {"commented_twice_or_out_of_sequence_is_ignored", t_commented_twice_or_out_of_sequence_is_ignored},
            {"rejected_is_counted_and_saturates", t_rejected_is_counted_and_saturates},
            {"facts_on_an_unknown_request_change_nothing", t_facts_on_an_unknown_request_change_nothing},
            {"other_types_change_nothing", t_other_types_change_nothing},
            {"a_fold_ignores_facts_it_does_not_consume", t_a_fold_ignores_facts_it_does_not_consume})
