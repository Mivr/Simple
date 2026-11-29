#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/feedback/requests/tests/reqfx.h"

enum { OUT_CAP = 8 };

static rfx_store_t g_st;
static uint32_t g_ids[OUT_CAP];
static const requests_change_t *g_changes[OUT_CAP];
static const requests_comment_entry_t *g_comments[OUT_CAP];

static void open_at(uint32_t author, uint8_t kind, int64_t at) {
    requests_open_t o = rfx_open(author, kind, 4, 0);
    o.at = at;
    (void)rfx_send(&g_st, REQUESTS_OPEN, &o, sizeof o);
}

static void set_at(uint32_t request, uint8_t status, int64_t at) {
    requests_status_t x = rfx_status(request, RFX_TEO, status, 0);
    x.at = at;
    (void)rfx_send(&g_st, REQUESTS_SET_STATUS, &x, sizeof x);
}

static void start(void) {
    rfx_reset(&g_st);
    open_at(RFX_MIRA, REQUESTS_FEATURE, RFX_NOW);
    open_at(RFX_TEO, REQUESTS_BUG, RFX_NOW + 10);
    open_at(RFX_MIRA, REQUESTS_BUG, RFX_NOW + 20);
    open_at(RFX_TEO, REQUESTS_FEATURE, RFX_NOW + 20);
    open_at(RFX_MIRA, REQUESTS_FEATURE, RFX_NOW + 5);
    set_at(5, REQUESTS_STATUS_PLANNED, RFX_NOW + 100);
    set_at(2, REQUESTS_STATUS_DONE, RFX_NOW + 50);
}

static bool listed(const requests_filter_t *f, size_t skip, size_t cap, const uint32_t *want, size_t n_want,
                   size_t want_total) {
    size_t total = 99, n;
    memset(g_ids, 0, sizeof g_ids);
    n = requests_list(&g_st.list, f, skip, g_ids, cap, &total);
    return n == n_want && total == want_total && (n_want == 0 || memcmp(g_ids, want, n_want * sizeof want[0]) == 0);
}

static void t_list_orders_by_status_time_then_id(ctest_t *t) {
    static const uint32_t want[] = {5, 2, 4, 3, 1};
    start();
    CHECK(t, listed(NULL, 0, OUT_CAP, want, 5, 5));
}

static void t_list_filters_by_author_kind_and_status(ctest_t *t) {
    static const uint32_t mira[] = {5, 3, 1}, bugs[] = {2, 3}, done[] = {2}, teo_features[] = {4};
    requests_filter_t f = {RFX_MIRA, 0, 0, 0};
    start();
    CHECK(t, listed(&f, 0, OUT_CAP, mira, 3, 3));
    f = (requests_filter_t){0, 0, REQUESTS_BUG, 0};
    CHECK(t, listed(&f, 0, OUT_CAP, bugs, 2, 2));
    f = (requests_filter_t){0, 1u << REQUESTS_STATUS_DONE, 0, 0};
    CHECK(t, listed(&f, 0, OUT_CAP, done, 1, 1));
    f = (requests_filter_t){RFX_TEO, 0, REQUESTS_FEATURE, 0};
    CHECK(t, listed(&f, 0, OUT_CAP, teo_features, 1, 1));
    f = (requests_filter_t){RFX_NOBODY + 9u, 0, 0, 0};
    CHECK(t, listed(&f, 0, OUT_CAP, NULL, 0, 0));
}

static void t_list_open_statuses_leave_out_finished_requests(ctest_t *t) {
    static const uint32_t open[] = {5, 4, 3, 1}, all[] = {5, 2, 4, 3, 1};
    requests_filter_t f = {0, REQUESTS_OPEN_STATUSES, 0, 0};
    start();
    CHECK(t, listed(&f, 0, OUT_CAP, open, 4, 4));
    f.statuses = REQUESTS_ALL_STATUSES;
    CHECK(t, listed(&f, 0, OUT_CAP, all, 5, 5));
}

static void t_list_skips_caps_and_counts(ctest_t *t) {
    static const uint32_t middle[] = {2, 4}, last[] = {1};
    size_t total = 0;
    start();
    CHECK(t, listed(NULL, 1, 2, middle, 2, 5));
    CHECK(t, listed(NULL, 4, OUT_CAP, last, 1, 5));
    CHECK(t, listed(NULL, 10, OUT_CAP, NULL, 0, 5));
    CHECK_EQ_U64(t, requests_list(&g_st.list, NULL, 0, NULL, 0, &total), 0);
    CHECK_EQ_U64(t, total, 5);
    CHECK_EQ_U64(t, requests_list(&g_st.list, NULL, 0, g_ids, 1, NULL), 1);
    CHECK_EQ_U64(t, g_ids[0], 5);
}

static void t_list_of_null_or_without_room_is_empty(ctest_t *t) {
    size_t total = 7;
    start();
    CHECK_EQ_U64(t, requests_list(NULL, NULL, 0, g_ids, OUT_CAP, &total), 0);
    CHECK_EQ_U64(t, total, 0);
    total = 7;
    CHECK_EQ_U64(t, requests_list(&g_st.list, NULL, 0, NULL, 1, &total), 0);
    CHECK_EQ_U64(t, total, 0);
}

static void add_history(void) {
    (void)rfx_change(&g_st, 1, RFX_MIRA, NULL, "");
    set_at(1, REQUESTS_STATUS_ACCEPTED, RFX_NOW + 200);
    (void)rfx_change(&g_st, 1, RFX_MIRA, "Lamp", NULL);
}

static void t_changes_of_a_request_in_history_order(ctest_t *t) {
    size_t total = 0;
    start();
    add_history();
    CHECK_EQ_U64(t, requests_changes(&g_st.history, 1, 0, g_changes, OUT_CAP, &total), 3);
    CHECK_EQ_U64(t, total, 3);
    CHECK_EQ_U64(t, g_changes[0]->edits, REQUESTS_EDITS_BODY);
    CHECK_EQ_U64(t, g_changes[1]->status, REQUESTS_STATUS_ACCEPTED);
    CHECK_EQ_U64(t, g_changes[1]->from, REQUESTS_STATUS_NEW);
    CHECK_EQ_U64(t, g_changes[2]->edits, REQUESTS_EDITS_TITLE);
    CHECK_EQ_U64(t, requests_changes(&g_st.history, 1, 2, g_changes, OUT_CAP, &total), 1);
    CHECK_EQ_U64(t, g_changes[0]->edits, REQUESTS_EDITS_TITLE);
    CHECK_EQ_U64(t, requests_changes(&g_st.history, 1, 0, g_changes, 1, &total), 1);
    CHECK_EQ_U64(t, total, 3);
    CHECK_EQ_U64(t, requests_changes(&g_st.history, 5, 0, g_changes, OUT_CAP, &total), 1);
    CHECK_EQ_U64(t, g_changes[0]->status, REQUESTS_STATUS_PLANNED);
}

static void t_changes_of_null_unknown_or_without_room_are_empty(ctest_t *t) {
    size_t total = 7;
    start();
    add_history();
    CHECK_EQ_U64(t, requests_changes(&g_st.history, 9, 0, g_changes, OUT_CAP, &total), 0);
    CHECK_EQ_U64(t, total, 0);
    total = 7;
    CHECK_EQ_U64(t, requests_changes(NULL, 1, 0, g_changes, OUT_CAP, &total), 0);
    CHECK_EQ_U64(t, total, 0);
    total = 7;
    CHECK_EQ_U64(t, requests_changes(&g_st.history, 1, 0, NULL, 2, &total), 0);
    CHECK_EQ_U64(t, total, 0);
    CHECK_EQ_U64(t, requests_changes(&g_st.history, 1, 0, NULL, 0, &total), 0);
    CHECK_EQ_U64(t, total, 3);
}

static void add_comments(void) {
    (void)rfx_add_comment(&g_st, 1, RFX_TEO, "one");
    (void)rfx_add_comment(&g_st, 2, RFX_TEO, "other");
    (void)rfx_add_comment(&g_st, 1, RFX_MIRA, "two");
    (void)rfx_add_comment(&g_st, 1, RFX_TEO, "three");
}

static void t_comments_of_a_request_in_id_order(ctest_t *t) {
    size_t total = 0;
    start();
    add_comments();
    CHECK_EQ_U64(t, requests_comments_of(&g_st.comments, 1, 0, g_comments, OUT_CAP, &total), 3);
    CHECK_EQ_U64(t, total, 3);
    CHECK(t, rfx_str_is(requests_comment_text(g_comments[0]), "one"));
    CHECK(t, rfx_str_is(requests_comment_text(g_comments[1]), "two"));
    CHECK_EQ_U64(t, g_comments[1]->author, RFX_MIRA);
    CHECK(t, rfx_str_is(requests_comment_text(g_comments[2]), "three"));
    CHECK_EQ_U64(t, requests_comments_of(&g_st.comments, 1, 1, g_comments, 1, &total), 1);
    CHECK(t, rfx_str_is(requests_comment_text(g_comments[0]), "two"));
    CHECK_EQ_U64(t, requests_comments_of(&g_st.comments, 1, 3, g_comments, OUT_CAP, NULL), 0);
    CHECK_EQ_U64(t, g_st.list.req[0].n_comments, 3);
    CHECK_EQ_U64(t, g_st.list.req[1].n_comments, 1);
}

static void t_comments_of_null_unknown_or_without_room_are_empty(ctest_t *t) {
    size_t total = 7;
    start();
    add_comments();
    CHECK_EQ_U64(t, requests_comments_of(&g_st.comments, 4, 0, g_comments, OUT_CAP, &total), 0);
    CHECK_EQ_U64(t, total, 0);
    total = 7;
    CHECK_EQ_U64(t, requests_comments_of(NULL, 1, 0, g_comments, OUT_CAP, &total), 0);
    CHECK_EQ_U64(t, total, 0);
    total = 7;
    CHECK_EQ_U64(t, requests_comments_of(&g_st.comments, 1, 0, NULL, 1, &total), 0);
    CHECK_EQ_U64(t, total, 0);
}

static void t_entry_selectors_take_null_and_bad_ids(ctest_t *t) {
    start();
    CHECK_EQ_U64(t, requests_count(&g_st.list), 5);
    CHECK_EQ_U64(t, requests_count(NULL), 0);
    CHECK(t, requests_get(&g_st.list, 5) == &g_st.list.req[4]);
    CHECK(t, requests_get(&g_st.list, 0) == NULL);
    CHECK(t, requests_get(&g_st.list, 6) == NULL);
    CHECK(t, requests_get(NULL, 1) == NULL);
    CHECK(t, !requests_title_complete(&g_st.list, 1));
    CHECK(t, !requests_title_complete(&g_st.list, 6));
    CHECK(t, !requests_title_complete(NULL, 1));
    CHECK_EQ_U64(t, requests_title(&g_st.list, 1).len, 0);
    CHECK_EQ_U64(t, requests_title(NULL, 1).len, 0);
}

static void t_text_selectors_take_null_and_bad_ids(ctest_t *t) {
    start();
    CHECK(t, requests_body_complete(&g_st.bodies, 1));
    CHECK(t, requests_body_complete(&g_st.bodies, REQUESTS_CAP));
    CHECK(t, !requests_body_complete(&g_st.bodies, 0));
    CHECK(t, !requests_body_complete(&g_st.bodies, REQUESTS_CAP + 1u));
    CHECK(t, !requests_body_complete(NULL, 1));
    CHECK_EQ_U64(t, requests_body(&g_st.bodies, 1).len, 0);
    CHECK_EQ_U64(t, requests_body(NULL, 1).len, 0);
    CHECK(t, !requests_comment_complete(NULL));
    CHECK_EQ_U64(t, requests_comment_text(NULL).len, 0);
    CHECK(t, !requests_comment_complete(&g_st.comments.comment[0]));
}

static void t_open_means_new_to_in_progress(ctest_t *t) {
    CHECK(t, !requests_is_open(0));
    CHECK(t, requests_is_open(REQUESTS_STATUS_NEW));
    CHECK(t, requests_is_open(REQUESTS_STATUS_ACCEPTED));
    CHECK(t, requests_is_open(REQUESTS_STATUS_PLANNED));
    CHECK(t, requests_is_open(REQUESTS_STATUS_IN_PROGRESS));
    CHECK(t, !requests_is_open(REQUESTS_STATUS_DONE));
    CHECK(t, !requests_is_open(REQUESTS_STATUS_DECLINED));
    CHECK(t, !requests_is_open(REQUESTS_STATUS_DUPLICATE));
    CHECK(t, !requests_is_open(REQUESTS_STATUS_WITHDRAWN));
    CHECK(t, !requests_is_open(9));
    CHECK_EQ_U64(t, REQUESTS_OPEN_STATUSES, 0x1E);
    CHECK_EQ_U64(t, REQUESTS_ALL_STATUSES, 0x1FE);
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
