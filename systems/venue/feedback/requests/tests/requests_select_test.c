#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/requests/tests/requests_bench.h"

enum { OUT_CAP = 8 };

static uint32_t ids[OUT_CAP];
static const requests_change *changes[OUT_CAP];
static const requests_comment_entry *comments[OUT_CAP];

static void open_at(uint32_t author, uint8_t kind, int64_t offset) {
    bench_set_time(bench_seconds(BENCH_NOW + offset));
    (void)bench_seed_request(author, kind, "Idea", "");
}

static void set_at(uint32_t request, uint8_t status, int64_t offset) {
    bench_status change = {BENCH_TEO, request, 0, status, NULL};
    bench_set_time(bench_seconds(BENCH_NOW + offset));
    (void)bench_seed_status(&change);
}

static bool start(void) {
    if (!requests_bench_open()) return false;
    open_at(BENCH_MIRA, FEEDBACK_KIND_FEATURE, 0);
    open_at(BENCH_TEO, FEEDBACK_KIND_BUG, 10);
    open_at(BENCH_MIRA, FEEDBACK_KIND_BUG, 20);
    open_at(BENCH_TEO, FEEDBACK_KIND_FEATURE, 20);
    open_at(BENCH_MIRA, FEEDBACK_KIND_FEATURE, 5);
    set_at(5, FEEDBACK_STATUS_PLANNED, 100);
    set_at(2, FEEDBACK_STATUS_DONE, 50);
    return requests_bench_book()->n_requests == 5;
}

static bool listed(const requests_filter *filter, const requests_page *window, const uint32_t *want, size_t want_count) {
    requests_page page = *window;
    size_t count;
    memset(ids, 0, sizeof ids);
    count = requests_list(requests_bench_book(), filter, ids, &page);
    return count == want_count && (want_count == 0 || memcmp(ids, want, want_count * sizeof want[0]) == 0);
}

static size_t listed_total(const requests_filter *filter) {
    requests_page page = {.room = OUT_CAP};
    (void)requests_list(requests_bench_book(), filter, ids, &page);
    return page.total;
}

static void t_list_orders_by_status_time_then_id(ctest_t *test) {
    static const uint32_t want[] = {5, 2, 4, 3, 1};
    CHECK(test, start());
    CHECK(test, listed(NULL, &(requests_page){0, OUT_CAP, 0}, want, 5));
    CHECK_EQ_U64(test, listed_total(NULL), 5);
}

static void t_list_filters_by_author_kind_and_status(ctest_t *test) {
    static const uint32_t mira[] = {5, 3, 1}, bugs[] = {2, 3}, done[] = {2}, teo_features[] = {4};
    requests_filter filter = {BENCH_MIRA, 0, 0, 0};
    CHECK(test, start());
    CHECK(test, listed(&filter, &(requests_page){0, OUT_CAP, 0}, mira, 3));
    filter = (requests_filter){0, 0, FEEDBACK_KIND_BUG, 0};
    CHECK(test, listed(&filter, &(requests_page){0, OUT_CAP, 0}, bugs, 2));
    filter = (requests_filter){0, 1u << FEEDBACK_STATUS_DONE, 0, 0};
    CHECK(test, listed(&filter, &(requests_page){0, OUT_CAP, 0}, done, 1));
    filter = (requests_filter){BENCH_TEO, 0, FEEDBACK_KIND_FEATURE, 0};
    CHECK(test, listed(&filter, &(requests_page){0, OUT_CAP, 0}, teo_features, 1));
    filter = (requests_filter){9, 0, 0, 0};
    CHECK(test, listed(&filter, &(requests_page){0, OUT_CAP, 0}, NULL, 0));
    CHECK_EQ_U64(test, listed_total(&filter), 0);
}

static void t_list_open_statuses_leave_out_finished_requests(ctest_t *test) {
    static const uint32_t open[] = {5, 4, 3, 1}, all[] = {5, 2, 4, 3, 1};
    requests_filter filter = {0, REQUESTS_OPEN_STATUSES, 0, 0};
    CHECK(test, start());
    CHECK(test, listed(&filter, &(requests_page){0, OUT_CAP, 0}, open, 4));
    CHECK_EQ_U64(test, listed_total(&filter), 4);
    filter.statuses = REQUESTS_ALL_STATUSES;
    CHECK(test, listed(&filter, &(requests_page){0, OUT_CAP, 0}, all, 5));
}

static void t_list_skips_caps_and_counts(ctest_t *test) {
    static const uint32_t middle[] = {2, 4}, last[] = {1};
    requests_page page = {0, 0, 0};
    requests_page one = {0, 1, 0};
    CHECK(test, start());
    CHECK(test, listed(NULL, &(requests_page){1, 2, 0}, middle, 2));
    CHECK(test, listed(NULL, &(requests_page){4, OUT_CAP, 0}, last, 1));
    CHECK(test, listed(NULL, &(requests_page){10, OUT_CAP, 0}, NULL, 0));
    CHECK_EQ_U64(test, requests_list(requests_bench_book(), NULL, NULL, &page), 0);
    CHECK_EQ_U64(test, page.total, 5);
    CHECK_EQ_U64(test, requests_list(requests_bench_book(), NULL, ids, &one), 1);
    CHECK_EQ_U64(test, ids[0], 5);
}

static void t_list_of_null_or_without_room_is_empty(ctest_t *test) {
    requests_page page = {0, OUT_CAP, 7};
    CHECK(test, start());
    CHECK_EQ_U64(test, requests_list(NULL, NULL, ids, &page), 0);
    CHECK_EQ_U64(test, page.total, 0);
    page = (requests_page){0, 1, 7};
    CHECK_EQ_U64(test, requests_list(requests_bench_book(), NULL, NULL, &page), 0);
    CHECK_EQ_U64(test, page.total, 0);
}

static void add_history(void) {
    bench_edit clear = {BENCH_MIRA, 1, FEEDBACK_EDITS_BODY, NULL, ""};
    bench_edit retitle = {BENCH_MIRA, 1, FEEDBACK_EDITS_TITLE, "Lamp", NULL};
    (void)bench_seed_edit(&clear);
    set_at(1, FEEDBACK_STATUS_ACCEPTED, 200);
    (void)bench_seed_edit(&retitle);
}

static void t_changes_of_a_request_in_history_order(ctest_t *test) {
    requests_page page = {0, OUT_CAP, 0};
    CHECK(test, start());
    add_history();
    CHECK_EQ_U64(test, requests_changes(requests_bench_book(), 1, changes, &page), 3);
    CHECK_EQ_U64(test, page.total, 3);
    CHECK_EQ_U64(test, changes[0]->edits, FEEDBACK_EDITS_BODY);
    CHECK_EQ_U64(test, changes[1]->status, FEEDBACK_STATUS_ACCEPTED);
    CHECK_EQ_U64(test, changes[1]->from_status, FEEDBACK_STATUS_NEW);
    CHECK_EQ_U64(test, changes[2]->edits, FEEDBACK_EDITS_TITLE);
    page = (requests_page){2, OUT_CAP, 0};
    CHECK_EQ_U64(test, requests_changes(requests_bench_book(), 1, changes, &page), 1);
    CHECK_EQ_U64(test, changes[0]->edits, FEEDBACK_EDITS_TITLE);
    page = (requests_page){0, 1, 0};
    CHECK_EQ_U64(test, requests_changes(requests_bench_book(), 1, changes, &page), 1);
    CHECK_EQ_U64(test, page.total, 3);
    page = (requests_page){0, OUT_CAP, 0};
    CHECK_EQ_U64(test, requests_changes(requests_bench_book(), 5, changes, &page), 1);
    CHECK_EQ_U64(test, changes[0]->status, FEEDBACK_STATUS_PLANNED);
}

static void t_changes_of_null_unknown_or_without_room_are_empty(ctest_t *test) {
    requests_page page = {0, OUT_CAP, 7};
    CHECK(test, start());
    add_history();
    CHECK_EQ_U64(test, requests_changes(requests_bench_book(), 9, changes, &page), 0);
    CHECK_EQ_U64(test, page.total, 0);
    page = (requests_page){0, OUT_CAP, 7};
    CHECK_EQ_U64(test, requests_changes(NULL, 1, changes, &page), 0);
    CHECK_EQ_U64(test, page.total, 0);
    page = (requests_page){0, 2, 7};
    CHECK_EQ_U64(test, requests_changes(requests_bench_book(), 1, NULL, &page), 0);
    CHECK_EQ_U64(test, page.total, 0);
    page = (requests_page){0, 0, 7};
    CHECK_EQ_U64(test, requests_changes(requests_bench_book(), 1, NULL, &page), 0);
    CHECK_EQ_U64(test, page.total, 3);
}

static void add_comments(void) {
    (void)bench_seed_comment(1, BENCH_TEO, "one");
    (void)bench_seed_comment(2, BENCH_TEO, "other");
    (void)bench_seed_comment(1, BENCH_MIRA, "two");
    (void)bench_seed_comment(1, BENCH_TEO, "three");
}

static void t_comments_of_a_request_in_id_order(ctest_t *test) {
    requests_page page = {0, OUT_CAP, 0};
    CHECK(test, start());
    add_comments();
    CHECK_EQ_U64(test, requests_comments_of(requests_bench_book(), 1, comments, &page), 3);
    CHECK_EQ_U64(test, page.total, 3);
    CHECK(test, requests_bench_text_is(requests_comment_text(requests_bench_book(), comments[0]), "one"));
    CHECK(test, requests_bench_text_is(requests_comment_text(requests_bench_book(), comments[1]), "two"));
    CHECK_EQ_U64(test, comments[1]->author, BENCH_MIRA);
    CHECK(test, requests_bench_text_is(requests_comment_text(requests_bench_book(), comments[2]), "three"));
    page = (requests_page){1, 1, 0};
    CHECK_EQ_U64(test, requests_comments_of(requests_bench_book(), 1, comments, &page), 1);
    CHECK(test, requests_bench_text_is(requests_comment_text(requests_bench_book(), comments[0]), "two"));
    page = (requests_page){3, OUT_CAP, 0};
    CHECK_EQ_U64(test, requests_comments_of(requests_bench_book(), 1, comments, &page), 0);
    CHECK_EQ_U64(test, requests_bench_book()->request[0].n_comments, 3);
    CHECK_EQ_U64(test, requests_bench_book()->request[1].n_comments, 1);
}

static void t_comments_of_null_unknown_or_without_room_are_empty(ctest_t *test) {
    requests_page page = {0, OUT_CAP, 7};
    CHECK(test, start());
    add_comments();
    CHECK_EQ_U64(test, requests_comments_of(requests_bench_book(), 4, comments, &page), 0);
    CHECK_EQ_U64(test, page.total, 0);
    page = (requests_page){0, OUT_CAP, 7};
    CHECK_EQ_U64(test, requests_comments_of(NULL, 1, comments, &page), 0);
    CHECK_EQ_U64(test, page.total, 0);
    page = (requests_page){0, 1, 7};
    CHECK_EQ_U64(test, requests_comments_of(requests_bench_book(), 1, NULL, &page), 0);
    CHECK_EQ_U64(test, page.total, 0);
}

static void t_entry_selectors_take_null_and_bad_ids(ctest_t *test) {
    CHECK(test, start());
    CHECK_EQ_U64(test, requests_count(requests_bench_book()), 5);
    CHECK_EQ_U64(test, requests_count(NULL), 0);
    CHECK(test, requests_get(requests_bench_book(), 5) == &requests_bench_book()->request[4]);
    CHECK(test, requests_get(requests_bench_book(), 0) == NULL);
    CHECK(test, requests_get(requests_bench_book(), 6) == NULL);
    CHECK(test, requests_get(NULL, 1) == NULL);
    CHECK(test, requests_title_complete(requests_bench_book(), 1));
    CHECK(test, !requests_title_complete(requests_bench_book(), 6));
    CHECK(test, !requests_title_complete(NULL, 1));
    CHECK(test, requests_bench_text_is(requests_title(requests_bench_book(), 1), "Idea"));
    CHECK_EQ_U64(test, requests_title(requests_bench_book(), 6).len, 0);
    CHECK_EQ_U64(test, requests_title(NULL, 1).len, 0);
}

static void t_text_selectors_take_null_and_bad_ids(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, requests_body_complete(requests_bench_book(), 1));
    CHECK(test, requests_body_complete(requests_bench_book(), 5));
    CHECK(test, !requests_body_complete(requests_bench_book(), 0));
    CHECK(test, !requests_body_complete(requests_bench_book(), FEEDBACK_CAP + 1u));
    CHECK(test, !requests_body_complete(NULL, 1));
    CHECK_EQ_U64(test, requests_body(requests_bench_book(), 1).len, 0);
    CHECK_EQ_U64(test, requests_body(NULL, 1).len, 0);
    CHECK(test, !requests_comment_complete(NULL));
    CHECK_EQ_U64(test, requests_comment_text(requests_bench_book(), NULL).len, 0);
    CHECK_EQ_U64(test, requests_comment_text(NULL, &requests_bench_book()->comment[0]).len, 0);
    CHECK(test, !requests_comment_complete(&requests_bench_book()->comment[0]));
}

static void t_open_means_new_to_in_progress(ctest_t *test) {
    static const bool open_of[] = {false, true, true, true, true, false, false, false, false, false};
    for (uint8_t status = 0; status < sizeof open_of / sizeof open_of[0]; status++) {
        CHECK_EQ_U64(test, requests_is_open(status), open_of[status]);
    }
    CHECK_EQ_U64(test, REQUESTS_OPEN_STATUSES, 0x1E);
    CHECK_EQ_U64(test, REQUESTS_ALL_STATUSES, 0x1FE);
}

CTEST_SUITE("requests_select",
            {"list_orders_by_status_time_then_id", t_list_orders_by_status_time_then_id},
            {"list_filters_by_author_kind_and_status", t_list_filters_by_author_kind_and_status},
            {"list_open_statuses_leave_out_finished_requests", t_list_open_statuses_leave_out_finished_requests},
            {"list_skips_caps_and_counts", t_list_skips_caps_and_counts},
            {"list_of_null_or_without_room_is_empty", t_list_of_null_or_without_room_is_empty},
            {"changes_of_a_request_in_history_order", t_changes_of_a_request_in_history_order},
            {"changes_of_null_unknown_or_without_room_are_empty", t_changes_of_null_unknown_or_without_room_are_empty},
            {"comments_of_a_request_in_id_order", t_comments_of_a_request_in_id_order},
            {"comments_of_null_unknown_or_without_room_are_empty", t_comments_of_null_unknown_or_without_room_are_empty},
            {"entry_selectors_take_null_and_bad_ids", t_entry_selectors_take_null_and_bad_ids},
            {"text_selectors_take_null_and_bad_ids", t_text_selectors_take_null_and_bad_ids},
            {"open_means_new_to_in_progress", t_open_means_new_to_in_progress})
