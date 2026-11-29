#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/feedback/requests/tests/reqfx.h"

static void t_text_limits_are_the_raised_ones(ctest_t *t) {
    CHECK_EQ_U64(t, REQUESTS_TITLE_MAX, 160);
    CHECK_EQ_U64(t, REQUESTS_BODY_MAX, 4096);
    CHECK_EQ_U64(t, REQUESTS_COMMENT_MAX, 1024);
    CHECK_EQ_U64(t, REQUESTS_NOTE_MAX, 48);
    CHECK_EQ_U64(t, REQUESTS_CAP, 1024);
    CHECK_EQ_U64(t, REQUESTS_COMMENTS_CAP, 4096);
    CHECK_EQ_U64(t, REQUESTS_CHANGES_CAP, 4096);
}

static void t_open_and_edit_payloads_are_pinned(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(requests_open_t), 24);
    CHECK_EQ_U64(t, offsetof(requests_open_t, at), 0);
    CHECK_EQ_U64(t, offsetof(requests_open_t, id), 8);
    CHECK_EQ_U64(t, offsetof(requests_open_t, author), 12);
    CHECK_EQ_U64(t, offsetof(requests_open_t, title_len), 16);
    CHECK_EQ_U64(t, offsetof(requests_open_t, body_len), 18);
    CHECK_EQ_U64(t, offsetof(requests_open_t, kind), 20);
    CHECK_EQ_U64(t, offsetof(requests_open_t, reserved), 21);
    CHECK_EQ_U64(t, sizeof(requests_edit_t), 24);
    CHECK_EQ_U64(t, offsetof(requests_edit_t, request), 8);
    CHECK_EQ_U64(t, offsetof(requests_edit_t, by), 12);
    CHECK_EQ_U64(t, offsetof(requests_edit_t, title_len), 16);
    CHECK_EQ_U64(t, offsetof(requests_edit_t, body_len), 18);
    CHECK_EQ_U64(t, offsetof(requests_edit_t, edits), 20);
    CHECK_EQ_U64(t, offsetof(requests_edit_t, reserved), 21);
}

static void t_status_comment_and_rejected_payloads_are_pinned(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(requests_status_t), 72);
    CHECK_EQ_U64(t, offsetof(requests_status_t, request), 8);
    CHECK_EQ_U64(t, offsetof(requests_status_t, by), 12);
    CHECK_EQ_U64(t, offsetof(requests_status_t, duplicate_of), 16);
    CHECK_EQ_U64(t, offsetof(requests_status_t, status), 20);
    CHECK_EQ_U64(t, offsetof(requests_status_t, from), 21);
    CHECK_EQ_U64(t, offsetof(requests_status_t, note_len), 22);
    CHECK_EQ_U64(t, offsetof(requests_status_t, reserved), 23);
    CHECK_EQ_U64(t, offsetof(requests_status_t, note), 24);
    CHECK_EQ_U64(t, sizeof(requests_comment_t), 24);
    CHECK_EQ_U64(t, offsetof(requests_comment_t, id), 8);
    CHECK_EQ_U64(t, offsetof(requests_comment_t, request), 12);
    CHECK_EQ_U64(t, offsetof(requests_comment_t, author), 16);
    CHECK_EQ_U64(t, offsetof(requests_comment_t, len), 20);
    CHECK_EQ_U64(t, offsetof(requests_comment_t, reserved), 22);
    CHECK_EQ_U64(t, sizeof(requests_rejected_t), 8);
    CHECK_EQ_U64(t, offsetof(requests_rejected_t, subject), 0);
    CHECK_EQ_U64(t, offsetof(requests_rejected_t, command), 4);
    CHECK_EQ_U64(t, offsetof(requests_rejected_t, reason), 6);
    CHECK_EQ_U64(t, offsetof(requests_rejected_t, field), 7);
}

static void t_entry_and_list_slice_are_pinned(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(requests_entry_t), 216);
    CHECK_EQ_U64(t, offsetof(requests_entry_t, changed_utc), 8);
    CHECK_EQ_U64(t, offsetof(requests_entry_t, edited_utc), 16);
    CHECK_EQ_U64(t, offsetof(requests_entry_t, commented_utc), 24);
    CHECK_EQ_U64(t, offsetof(requests_entry_t, author), 32);
    CHECK_EQ_U64(t, offsetof(requests_entry_t, changed_by), 36);
    CHECK_EQ_U64(t, offsetof(requests_entry_t, duplicate_of), 40);
    CHECK_EQ_U64(t, offsetof(requests_entry_t, n_comments), 44);
    CHECK_EQ_U64(t, offsetof(requests_entry_t, title_len), 46);
    CHECK_EQ_U64(t, offsetof(requests_entry_t, title_state), 48);
    CHECK_EQ_U64(t, offsetof(requests_entry_t, kind), 52);
    CHECK_EQ_U64(t, offsetof(requests_entry_t, status), 53);
    CHECK_EQ_U64(t, offsetof(requests_entry_t, prev_status), 54);
    CHECK_EQ_U64(t, offsetof(requests_entry_t, title), 56);
    CHECK_EQ_U64(t, sizeof(requests_slice_t), 221192);
}

static void t_text_slices_follow_the_raised_limits(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(requests_body_t), 4104);
    CHECK_EQ_U64(t, offsetof(requests_body_t, state), 4);
    CHECK_EQ_U64(t, offsetof(requests_body_t, text), 8);
    CHECK_EQ_U64(t, sizeof(requests_bodies_t), 4202496);
    CHECK_EQ_U64(t, sizeof(requests_comment_entry_t), 1048);
    CHECK_EQ_U64(t, offsetof(requests_comment_entry_t, request), 8);
    CHECK_EQ_U64(t, offsetof(requests_comment_entry_t, author), 12);
    CHECK_EQ_U64(t, offsetof(requests_comment_entry_t, len), 16);
    CHECK_EQ_U64(t, offsetof(requests_comment_entry_t, state), 20);
    CHECK_EQ_U64(t, offsetof(requests_comment_entry_t, text), 24);
    CHECK_EQ_U64(t, sizeof(requests_comments_t), 4292616);
    CHECK_EQ_U64(t, sizeof(requests_change_t), 72);
    CHECK_EQ_U64(t, offsetof(requests_change_t, edits), 23);
    CHECK_EQ_U64(t, offsetof(requests_change_t, note), 24);
    CHECK_EQ_U64(t, sizeof(requests_history_t), 294920);
    CHECK_EQ_U64(t, sizeof(requests_filter_t), 8);
}

static bool row_is(const ev_type_t *r, uint16_t id, uint8_t cls, size_t payload, const char *name) {
    return r != NULL && r->id == id && r->ver == 1 && r->cls == cls && r->rank == 0 && r->payload == payload &&
           strcmp(r->name, name) == 0;
}

static void t_command_rows_are_ephemeral(ctest_t *t) {
    CHECK_EQ_U64(t, requests_n_types, 13);
    CHECK(t, ev_table_check(requests_types, requests_n_types));
    CHECK(t, row_is(&requests_types[0], 0x0300, EV_EPHEMERAL, 24, "requests.open"));
    CHECK(t, row_is(&requests_types[1], 0x0301, EV_EPHEMERAL, 72, "requests.put_text"));
    CHECK(t, row_is(&requests_types[2], 0x0302, EV_EPHEMERAL, 24, "requests.edit"));
    CHECK(t, row_is(&requests_types[3], 0x0303, EV_EPHEMERAL, 72, "requests.set_status"));
    CHECK(t, row_is(&requests_types[4], 0x0304, EV_EPHEMERAL, 24, "requests.comment"));
}

static void t_fact_rows_are_durable(ctest_t *t) {
    CHECK(t, row_is(&requests_types[5], 0x0340, EV_DURABLE, 24, "requests.opened"));
    CHECK(t, row_is(&requests_types[6], 0x0341, EV_DURABLE, 72, "requests.title_part"));
    CHECK(t, row_is(&requests_types[7], 0x0342, EV_DURABLE, 72, "requests.body_part"));
    CHECK(t, row_is(&requests_types[8], 0x0343, EV_DURABLE, 24, "requests.edited"));
    CHECK(t, row_is(&requests_types[9], 0x0344, EV_DURABLE, 72, "requests.status_set"));
    CHECK(t, row_is(&requests_types[10], 0x0345, EV_DURABLE, 24, "requests.commented"));
    CHECK(t, row_is(&requests_types[11], 0x0346, EV_DURABLE, 72, "requests.comment_part"));
    CHECK(t, row_is(&requests_types[12], 0x0347, EV_DURABLE, 8, "requests.rejected"));
}

static void t_row_finds_each_type_and_nothing_else(ctest_t *t) {
    size_t i;
    for (i = 0; i < requests_n_types; i++) {
        CHECK(t, requests_row(requests_types[i].id) == &requests_types[i]);
    }
    CHECK(t, requests_row(0) == NULL);
    CHECK(t, requests_row(0x0305) == NULL);
    CHECK(t, requests_row(0x0348) == NULL);
    CHECK(t, requests_row(0x0100) == NULL);
}

static bool same_list(const uint16_t *a, uint8_t n, const uint16_t *b, uint8_t m) {
    return n == m && memcmp(a, b, n * sizeof a[0]) == 0;
}

static const uint16_t g_list_in[] = {REQUESTS_OPENED,     REQUESTS_TITLE_PART, REQUESTS_EDITED,
                                     REQUESTS_STATUS_SET, REQUESTS_COMMENTED,  REQUESTS_REJECTED};
static const uint16_t g_bodies_in[] = {REQUESTS_OPENED, REQUESTS_BODY_PART, REQUESTS_EDITED};
static const uint16_t g_comments_in[] = {REQUESTS_COMMENTED, REQUESTS_COMMENT_PART};
static const uint16_t g_history_in[] = {REQUESTS_EDITED, REQUESTS_STATUS_SET};

static bool fold_is(const club_fold_t *f, uint8_t slice, size_t bytes, rx_fold_fn fn, const uint16_t *in,
                    uint8_t n_in) {
    return f->slice == slice && f->bytes == bytes && f->fn == fn && same_list(f->in, f->n_in, in, n_in);
}

static void t_module_lists_four_folds(ctest_t *t) {
    const club_fold_t *f = requests_module.folds;
    CHECK_EQ_STR(t, requests_module.name, "requests");
    CHECK(t, requests_module.types == requests_types);
    CHECK_EQ_U64(t, requests_module.n_types, 13);
    CHECK_EQ_U64(t, requests_module.n_folds, 4);
    CHECK_EQ_U64(t, REQUESTS_SLICE_LIST, CLUB_SLICE_FEEDBACK);
    CHECK(t, fold_is(&f[0], REQUESTS_SLICE_LIST, sizeof(requests_slice_t), requests_fold_list, g_list_in, 6));
    CHECK(t, fold_is(&f[1], REQUESTS_SLICE_BODIES, sizeof(requests_bodies_t), requests_fold_bodies, g_bodies_in, 3));
    CHECK(t, fold_is(&f[2], REQUESTS_SLICE_COMMENTS, sizeof(requests_comments_t), requests_fold_comments,
                     g_comments_in, 2));
    CHECK(t, fold_is(&f[3], REQUESTS_SLICE_HISTORY, sizeof(requests_history_t), requests_fold_history,
                     g_history_in, 2));
}

static const uint16_t g_react_in[] = {REQUESTS_OPEN, REQUESTS_PUT_TEXT, REQUESTS_EDIT, REQUESTS_SET_STATUS,
                                      REQUESTS_COMMENT};
static const uint8_t g_reads[] = {REQUESTS_SLICE_LIST, REQUESTS_SLICE_BODIES, REQUESTS_SLICE_COMMENTS,
                                  REQUESTS_SLICE_HISTORY};
static const uint16_t g_emits[] = {REQUESTS_OPENED,     REQUESTS_TITLE_PART, REQUESTS_BODY_PART,
                                   REQUESTS_EDITED,     REQUESTS_STATUS_SET, REQUESTS_COMMENTED,
                                   REQUESTS_COMMENT_PART, REQUESTS_REJECTED};

static void t_module_lists_one_domain_reactor(ctest_t *t) {
    const club_reactor_t *r = requests_module.reactors;
    CHECK_EQ_U64(t, requests_module.n_reactors, 1);
    CHECK(t, r->fn == requests_react);
    CHECK(t, same_list(r->in, r->n_in, g_react_in, 5));
    CHECK_EQ_U64(t, r->n_reads, 4);
    CHECK_EQ_MEM(t, r->reads, r->n_reads, g_reads, sizeof g_reads);
    CHECK(t, same_list(r->emits, r->n_emits, g_emits, 8));
    CHECK_EQ_U64(t, r->max_emit, 1);
    CHECK_EQ_U64(t, r->rank, CLUB_RANK_DOMAIN);
}

CTEST_SUITE("requests_layout",
    {"text_limits_are_the_raised_ones", t_text_limits_are_the_raised_ones},
    {"open_and_edit_payloads_are_pinned", t_open_and_edit_payloads_are_pinned},
    {"status_comment_and_rejected_payloads_are_pinned", t_status_comment_and_rejected_payloads_are_pinned},
    {"entry_and_list_slice_are_pinned", t_entry_and_list_slice_are_pinned},
    {"text_slices_follow_the_raised_limits", t_text_slices_follow_the_raised_limits},
    {"command_rows_are_ephemeral", t_command_rows_are_ephemeral},
    {"fact_rows_are_durable", t_fact_rows_are_durable},
    {"row_finds_each_type_and_nothing_else", t_row_finds_each_type_and_nothing_else},
    {"module_lists_four_folds", t_module_lists_four_folds},
    {"module_lists_one_domain_reactor", t_module_lists_one_domain_reactor})
