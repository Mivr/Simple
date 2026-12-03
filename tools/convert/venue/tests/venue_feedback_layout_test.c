#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/textparts/textparts.h"
#include "systems/club/feedback/requests/requests.h"
#include "tools/convert/venue/old/old_feedback.h"

static void kinds(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_REQUESTS_OPEN, REQUESTS_OPEN);
    CHECK_EQ_U64(test, OLD_REQUESTS_COMMENT, REQUESTS_COMMENT);
    CHECK_EQ_U64(test, OLD_REQUESTS_OPENED, REQUESTS_OPENED);
    CHECK_EQ_U64(test, OLD_REQUESTS_TITLE_PART, REQUESTS_TITLE_PART);
    CHECK_EQ_U64(test, OLD_REQUESTS_BODY_PART, REQUESTS_BODY_PART);
    CHECK_EQ_U64(test, OLD_REQUESTS_EDITED, REQUESTS_EDITED);
    CHECK_EQ_U64(test, OLD_REQUESTS_STATUS_SET, REQUESTS_STATUS_SET);
    CHECK_EQ_U64(test, OLD_REQUESTS_COMMENTED, REQUESTS_COMMENTED);
    CHECK_EQ_U64(test, OLD_REQUESTS_COMMENT_PART, REQUESTS_COMMENT_PART);
    CHECK_EQ_U64(test, OLD_REQUESTS_REJECTED, REQUESTS_REJECTED);
    CHECK_EQ_U64(test, OLD_REQUESTS_FIELD_TITLE, REQUESTS_FIELD_TITLE);
    CHECK_EQ_U64(test, OLD_REQUESTS_FIELD_BODY, REQUESTS_FIELD_BODY);
    CHECK_EQ_U64(test, OLD_REQUESTS_FIELD_COMMENT, REQUESTS_FIELD_COMMENT);
    CHECK_EQ_U64(test, OLD_REQUESTS_EDITS_TITLE, REQUESTS_EDITS_TITLE);
    CHECK_EQ_U64(test, OLD_REQUESTS_EDITS_BODY, REQUESTS_EDITS_BODY);
}

static void limits(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_REQUESTS_NOTE_BYTES, REQUESTS_NOTE_MAX);
    CHECK_EQ_U64(test, OLD_REQUESTS_TITLE_MAX, REQUESTS_TITLE_MAX);
    CHECK_EQ_U64(test, OLD_REQUESTS_BODY_MAX, REQUESTS_BODY_MAX);
    CHECK_EQ_U64(test, OLD_REQUESTS_COMMENT_MAX, REQUESTS_COMMENT_MAX);
    CHECK_EQ_U64(test, OLD_REQUESTS_PART_BYTES, TEXTPARTS_PART_BYTES);
    CHECK_EQ_U64(test, OLD_REQUESTS_OWNER_BYTES, TEXTPARTS_OWNER_BYTES);
}

static void open_and_edit(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_requests_open_t), sizeof(requests_open_t));
    CHECK_EQ_U64(test, offsetof(old_requests_open_t, request_id), offsetof(requests_open_t, id));
    CHECK_EQ_U64(test, offsetof(old_requests_open_t, author), offsetof(requests_open_t, author));
    CHECK_EQ_U64(test, offsetof(old_requests_open_t, title_len), offsetof(requests_open_t, title_len));
    CHECK_EQ_U64(test, offsetof(old_requests_open_t, body_len), offsetof(requests_open_t, body_len));
    CHECK_EQ_U64(test, offsetof(old_requests_open_t, kind), offsetof(requests_open_t, kind));
    CHECK_EQ_U64(test, offsetof(old_requests_open_t, reserved), offsetof(requests_open_t, reserved));
    CHECK_EQ_U64(test, sizeof(old_requests_edit_t), sizeof(requests_edit_t));
    CHECK_EQ_U64(test, offsetof(old_requests_edit_t, request), offsetof(requests_edit_t, request));
    CHECK_EQ_U64(test, offsetof(old_requests_edit_t, person), offsetof(requests_edit_t, by));
    CHECK_EQ_U64(test, offsetof(old_requests_edit_t, title_len), offsetof(requests_edit_t, title_len));
    CHECK_EQ_U64(test, offsetof(old_requests_edit_t, body_len), offsetof(requests_edit_t, body_len));
    CHECK_EQ_U64(test, offsetof(old_requests_edit_t, edits), offsetof(requests_edit_t, edits));
    CHECK_EQ_U64(test, offsetof(old_requests_edit_t, reserved), offsetof(requests_edit_t, reserved));
}

static void status(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_requests_status_t), sizeof(requests_status_t));
    CHECK_EQ_U64(test, offsetof(old_requests_status_t, request), offsetof(requests_status_t, request));
    CHECK_EQ_U64(test, offsetof(old_requests_status_t, person), offsetof(requests_status_t, by));
    CHECK_EQ_U64(test, offsetof(old_requests_status_t, duplicate_of), offsetof(requests_status_t, duplicate_of));
    CHECK_EQ_U64(test, offsetof(old_requests_status_t, status), offsetof(requests_status_t, status));
    CHECK_EQ_U64(test, offsetof(old_requests_status_t, from), offsetof(requests_status_t, from));
    CHECK_EQ_U64(test, offsetof(old_requests_status_t, note_len), offsetof(requests_status_t, note_len));
    CHECK_EQ_U64(test, offsetof(old_requests_status_t, reserved), offsetof(requests_status_t, reserved));
    CHECK_EQ_U64(test, offsetof(old_requests_status_t, note), offsetof(requests_status_t, note));
}

static void comment_and_rejection(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_requests_comment_t), sizeof(requests_comment_t));
    CHECK_EQ_U64(test, offsetof(old_requests_comment_t, comment_id), offsetof(requests_comment_t, id));
    CHECK_EQ_U64(test, offsetof(old_requests_comment_t, request), offsetof(requests_comment_t, request));
    CHECK_EQ_U64(test, offsetof(old_requests_comment_t, author), offsetof(requests_comment_t, author));
    CHECK_EQ_U64(test, offsetof(old_requests_comment_t, len), offsetof(requests_comment_t, len));
    CHECK_EQ_U64(test, offsetof(old_requests_comment_t, reserved), offsetof(requests_comment_t, reserved));
    CHECK_EQ_U64(test, sizeof(old_requests_rejected_t), sizeof(requests_rejected_t));
    CHECK_EQ_U64(test, offsetof(old_requests_rejected_t, command), offsetof(requests_rejected_t, command));
    CHECK_EQ_U64(test, offsetof(old_requests_rejected_t, reason), offsetof(requests_rejected_t, reason));
    CHECK_EQ_U64(test, offsetof(old_requests_rejected_t, field), offsetof(requests_rejected_t, field));
}

static void part(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_requests_part_t), sizeof(textparts_part_t));
    CHECK_EQ_U64(test, offsetof(old_requests_part_t, field), offsetof(textparts_part_t, field));
    CHECK_EQ_U64(test, offsetof(old_requests_part_t, part), offsetof(textparts_part_t, part));
    CHECK_EQ_U64(test, offsetof(old_requests_part_t, parts), offsetof(textparts_part_t, n_parts));
    CHECK_EQ_U64(test, offsetof(old_requests_part_t, length), offsetof(textparts_part_t, len));
    CHECK_EQ_U64(test, offsetof(old_requests_part_t, text), offsetof(textparts_part_t, text));
}

static void t_vendored_feedback_layouts_equal_old_headers(ctest_t *test) {
    kinds(test);
    limits(test);
    open_and_edit(test);
    status(test);
    comment_and_rejection(test);
    part(test);
}

CTEST_SUITE("venue_feedback_layout",
            {"vendored_feedback_layouts_equal_old_headers", t_vendored_feedback_layouts_equal_old_headers})
