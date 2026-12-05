#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/textparts/textparts.h"
#include "systems/club/notify/alerts/alerts.h"
#include "tools/convert/front/old/old_notify.h"

static void t_the_old_kind_numbers_equal_the_old_header(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_NOTIFY_MARK_DONE, NOTIFY_MARK_DONE);
    CHECK_EQ_U64(test, OLD_NOTIFY_PUT_NOTE, NOTIFY_PUT_NOTE);
    CHECK_EQ_U64(test, OLD_NOTIFY_OPENED, NOTIFY_OPENED);
    CHECK_EQ_U64(test, OLD_NOTIFY_DONE, NOTIFY_DONE);
    CHECK_EQ_U64(test, OLD_NOTIFY_NOTE_SET, NOTIFY_NOTE_SET);
    CHECK_EQ_U64(test, OLD_NOTIFY_REJECTED, NOTIFY_REJECTED);
    CHECK_EQ_U64(test, OLD_NOTIFY_RAISE, NOTIFY_RAISE);
    CHECK_EQ_U64(test, OLD_NOTIFY_VERSION, NOTIFY_TYPE_VERSION);
}

static void t_the_old_limits_equal_the_old_header(ctest_t *test) {
    CHECK_EQ_U64(test, OLD_NOTIFY_TITLE_BYTES, NOTIFY_TITLE_BYTES);
    CHECK_EQ_U64(test, OLD_NOTIFY_NOTE_MAX, NOTIFY_NOTE_MAX);
    CHECK_EQ_U64(test, OLD_NOTIFY_NOTE_POOL, NOTIFY_NOTE_POOL);
    CHECK_EQ_U64(test, OLD_NOTIFY_NOTE_FIELD, NOTIFY_FIELD_NOTE);
    CHECK_EQ_U64(test, OLD_NOTIFY_SUBJECT_BYTES, CLUB_ID_BYTES);
    CHECK_EQ_U64(test, OLD_NOTIFY_PART_BYTES, TEXTPARTS_PART_BYTES);
}

static void t_the_opened_layout_equals_the_old_header(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_notify_opened_t), sizeof(notify_opened_t));
    CHECK_EQ_U64(test, offsetof(old_notify_opened_t, raised_utc), offsetof(notify_opened_t, raised_utc));
    CHECK_EQ_U64(test, offsetof(old_notify_opened_t, amount_cents), offsetof(notify_opened_t, amount_cents));
    CHECK_EQ_U64(test, offsetof(old_notify_opened_t, subject), offsetof(notify_opened_t, subject));
    CHECK_EQ_U64(test, offsetof(old_notify_opened_t, title), offsetof(notify_opened_t, title));
    CHECK_EQ_U64(test, offsetof(old_notify_opened_t, night), offsetof(notify_opened_t, night));
    CHECK_EQ_U64(test, offsetof(old_notify_opened_t, kind), offsetof(notify_opened_t, kind));
    CHECK_EQ_U64(test, offsetof(old_notify_opened_t, reserved), offsetof(notify_opened_t, reserved));
}

static void t_the_done_layout_equals_the_old_header(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_notify_done_t), sizeof(notify_done_t));
    CHECK_EQ_U64(test, offsetof(old_notify_done_t, notification), offsetof(notify_done_t, id));
    CHECK_EQ_U64(test, offsetof(old_notify_done_t, person), offsetof(notify_done_t, person));
    CHECK_EQ_U64(test, offsetof(old_notify_done_t, done_utc), offsetof(notify_done_t, done_utc));
    CHECK_EQ_U64(test, offsetof(old_notify_done_t, note_len), offsetof(notify_done_t, note_len));
    CHECK_EQ_U64(test, offsetof(old_notify_done_t, reserved), offsetof(notify_done_t, reserved));
}

static void t_the_rejected_and_part_layouts_equal_the_old_headers(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(old_notify_rejected_t), sizeof(notify_rejected_t));
    CHECK_EQ_U64(test, offsetof(old_notify_rejected_t, notification), offsetof(notify_rejected_t, id));
    CHECK_EQ_U64(test, offsetof(old_notify_rejected_t, command), offsetof(notify_rejected_t, command));
    CHECK_EQ_U64(test, offsetof(old_notify_rejected_t, reason), offsetof(notify_rejected_t, reason));
    CHECK_EQ_U64(test, offsetof(old_notify_rejected_t, reserved), offsetof(notify_rejected_t, reserved));
    CHECK_EQ_U64(test, sizeof(old_notify_part_t), sizeof(textparts_part_t));
    CHECK_EQ_U64(test, offsetof(old_notify_part_t, field), offsetof(textparts_part_t, field));
    CHECK_EQ_U64(test, offsetof(old_notify_part_t, text), offsetof(textparts_part_t, text));
}

CTEST_SUITE("front_layout", {"the_old_kind_numbers_equal_the_old_header", t_the_old_kind_numbers_equal_the_old_header},
            {"the_old_limits_equal_the_old_header", t_the_old_limits_equal_the_old_header},
            {"the_opened_layout_equals_the_old_header", t_the_opened_layout_equals_the_old_header},
            {"the_done_layout_equals_the_old_header", t_the_done_layout_equals_the_old_header},
            {"the_rejected_and_part_layouts_equal_the_old_headers", t_the_rejected_and_part_layouts_equal_the_old_headers})
