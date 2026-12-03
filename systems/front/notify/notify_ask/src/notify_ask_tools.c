#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argday/argday.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argtext/argtext.h"
#include "systems/front/notify/notify_ask/src/notify_ask_glue.h"

enum { NOTIFY_ASK_UNKNOWN_BYTES = 64 };

static const char *const notify_ask_list_names[] = {"status", "from_date", "to_date", "offset"};

static const char *const notify_ask_mark_names[] = {"notification_id", "note"};

static const char *const notify_ask_status_names[] = {"open", "done", "all"};

static const args_keys notify_ask_list_keys = {.names = notify_ask_list_names, .count = 4,
                                               .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                                               .after = "."};

static const args_keys notify_ask_mark_keys = {.names = notify_ask_mark_names, .count = 2,
                                               .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                                               .after = "."};

static const args_keys notify_ask_status_words = {.names = notify_ask_status_names, .count = 3,
                                                  .echo = ARGS_ECHO_NONE, .before = NULL, .after = NULL};

static const args_field notify_ask_status_field = {.name = "status", .missing = NULL,
                                                   .wrong = "status: give open, done or all.", .bad = NULL,
                                                   .low = 0, .high = 0};

static const args_field notify_ask_from_field = {
    .name = "from_date", .missing = NULL,
    .wrong = "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", .bad = NULL, .low = 0,
    .high = 0};

static const args_field notify_ask_to_field = {
    .name = "to_date", .missing = NULL,
    .wrong = "to_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", .bad = NULL, .low = 0,
    .high = 0};

static const args_field notify_ask_offset_field = {.name = "offset", .missing = NULL,
                                                   .wrong = "offset: give a whole number from 0 to 2048.",
                                                   .bad = NULL, .low = 0, .high = NOTIFY_CAP};

static const args_field notify_ask_id_field = {.name = "notification_id", .missing = "notification_id: required.",
                                               .wrong = "notification_id: give a whole number from 1 to 2048.",
                                               .bad = NULL, .low = 1, .high = NOTIFY_CAP};

static const args_field notify_ask_note_field = {.name = "note", .missing = NULL,
                                                 .wrong = "note: give 1 to 160 bytes of text without line breaks.",
                                                 .bad = NULL, .low = 1, .high = NOTIFY_NOTE_MAX};

static void notify_ask_dates(const notify_ask_run *run, notify_answered *answered) {
    int32_t from_day = NOTIFY_ASK_NO_LOWER_DAY;
    int32_t to_day = NOTIFY_ASK_NO_UPPER_DAY;
    (void)argday_day_2000(run->reader, &notify_ask_from_field, &from_day);
    (void)argday_day_2000(run->reader, &notify_ask_to_field, &to_day);
    if (!args_failing(run->reader) && to_day < from_day) args_fail(run->reader, "to_date: must not be before from_date.");
    answered->from_day = from_day;
    answered->to_day = to_day;
}

static void notify_ask_status(const notify_ask_run *run, notify_answered *answered) {
    argpick_choice status = {.words = &notify_ask_status_words, .closing = NULL, .choice = 0};
    answered->show = NOTIFY_SHOW_OPEN;
    if (argpick_exact_word(run->reader, &notify_ask_status_field, &status) != ARGS_GIVEN) return;
    answered->show = (uint8_t)(status.choice + NOTIFY_SHOW_OPEN);
}

void notify_ask_list(const notify_ask_run *run) {
    uint64_t offset = 0;
    notify_answered answered = {.show = NOTIFY_SHOW_OPEN};
    (void)args_known(run->reader, &notify_ask_list_keys);
    notify_ask_status(run, &answered);
    notify_ask_dates(run, &answered);
    (void)args_u64(run->reader, &notify_ask_offset_field, &offset);
    if (args_failing(run->reader)) {
        notify_ask_refuse(run);
        return;
    }
    if (run->list == NULL) {
        notify_ask_broken(run->call, run->out);
        return;
    }
    answered.offset = (uint16_t)offset;
    notify_ask_read(run, &answered);
}

static void notify_ask_unknown(const notify_ask_run *run, uint64_t notification) {
    char storage[NOTIFY_ASK_UNKNOWN_BYTES];
    core_buf_t line;
    (void)core_buf_init(&line, storage, sizeof storage);
    core_buf_put_str(&line, core_str_from_cstr("notification_id: no notification "));
    core_buf_put_u64(&line, notification);
    core_buf_put_char(&line, '.');
    args_fail(run->reader, core_buf_cstr(&line));
}

static void notify_ask_send(const notify_ask_run *run, uint32_t notification, core_str_t note) {
    notify_mark_done request = {.call = *run->call, .notification = notification, .note_bytes = (uint16_t)note.len};
    unsigned char *tail = notify_ask_emit_notify_mark_done(run->out, &request, (uint32_t)note.len);
    if (tail == NULL) return;
    if (note.len > 0u) memcpy(tail, note.ptr, note.len);
    ev_commit(run->out);
}

void notify_ask_mark(const notify_ask_run *run) {
    uint64_t notification = 0;
    core_str_t note = {NULL, 0};
    (void)args_known(run->reader, &notify_ask_mark_keys);
    if (args_u64(run->reader, &notify_ask_id_field, &notification) == ARGS_GIVEN && run->list != NULL &&
        alerts_get(run->list, (uint32_t)notification) == NULL) {
        notify_ask_unknown(run, notification);
    }
    (void)argtext_printable(run->reader, &notify_ask_note_field, &note);
    if (args_failing(run->reader)) {
        notify_ask_refuse(run);
        return;
    }
    if (run->list == NULL) {
        notify_ask_broken(run->call, run->out);
        return;
    }
    notify_ask_send(run, (uint32_t)notification, note);
}
