#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/args/args.h"
#include "lib/view/argtext/argtext.h"
#include "systems/money/books/ask_close/src/ask_close_glue.h"

static const char *const ask_close_month_names[] = {"month"};
static const char *const ask_close_view_words[] = {"accounting", "real", "both"};
static const char *const ask_close_part_words[] = {"manifest", "files", "bank_lines", "fiscal", "purchases", "cash"};
static const args_keys ask_close_views = {.names = ask_close_view_words, .count = 3};
static const args_keys ask_close_parts = {.names = ask_close_part_words, .count = 6};

static void ask_close_read_answer(const ask_close_run *run, books_answered *answered) {
    answered->outcome = BOOKS_OUTCOME_READ;
    ask_close_answer(run, answered, (core_str_t){NULL, 0});
}

static void ask_close_month_read(const ask_close_run *run, bool this_month) {
    books_answered answered;
    ask_close_month month;
    memset(&answered, 0, sizeof answered);
    (void)ask_close_keys(run, ask_close_month_names, 1);
    ask_close_month_of(run, false, &month);
    if (ask_close_settled(run)) return;
    answered.month_day = month.month_day;
    if (this_month && month.given == 0u) answered.month_day = eutime_month_first(run->reader->today);
    answered.month_given = month.given;
    ask_close_read_answer(run, &answered);
}

void ask_close_status(const ask_close_run *run) {
    ask_close_month_read(run, false);
}

void ask_close_devices(const ask_close_run *run) {
    ask_close_month_read(run, true);
}

void ask_close_fiscal(const ask_close_run *run) {
    ask_close_month_read(run, false);
}

void ask_close_pnl(const ask_close_run *run) {
    static const char *const names[] = {"month", "view"};
    args_field view = {.name = "view", .wrong = "view: give accounting, real or both."};
    books_answered answered;
    ask_close_month month;
    memset(&answered, 0, sizeof answered);
    (void)ask_close_keys(run, names, 2);
    ask_close_month_of(run, false, &month);
    answered.view = ask_close_chosen(run, &view, &ask_close_views, BOOKS_VIEW_ACCOUNTING);
    if (ask_close_settled(run)) return;
    answered.month_day = month.month_day;
    answered.month_given = month.given;
    ask_close_read_answer(run, &answered);
}

static void ask_close_offset(const ask_close_run *run, uint32_t *offset) {
    args_field field = {.name = "offset", .wrong = "offset: give a whole number from 0 to 65535.", .low = 0,
                        .high = ASK_CLOSE_OFFSET_MAX};
    uint64_t given = 0;
    if (args_u64(run->reader, &field, &given) == ARGS_GIVEN) *offset = (uint32_t)given;
}

static void ask_close_export_answer(const ask_close_run *run, books_answered *answered) {
    if (monthend_month_closed(run->reads->months, answered->month_day)) {
        ask_close_read_answer(run, answered);
        return;
    }
    answered->outcome = BOOKS_OUTCOME_REFUSED;
    answered->reason = BOOKS_MONTHEND_REJECT_NOT_CLOSED;
    ask_close_answer(run, answered, (core_str_t){NULL, 0});
}

void ask_close_export(const ask_close_run *run) {
    static const char *const names[] = {"month", "part", "offset"};
    args_field part = {.name = "part", .missing = "part: required.",
                       .wrong = "part: give manifest, files, bank_lines, fiscal, purchases or cash."};
    books_answered answered;
    ask_close_month month;
    memset(&answered, 0, sizeof answered);
    (void)ask_close_keys(run, names, 3);
    ask_close_month_of(run, true, &month);
    answered.part = ask_close_chosen(run, &part, &ask_close_parts, 0);
    ask_close_offset(run, &answered.offset);
    if (ask_close_settled(run)) return;
    answered.month_day = month.month_day;
    answered.month_given = 1;
    ask_close_export_answer(run, &answered);
}

void ask_close_close(const ask_close_run *run) {
    books_monthend_close request;
    ask_close_month month;
    memset(&request, 0, sizeof request);
    (void)ask_close_keys(run, ask_close_month_names, 1);
    ask_close_month_of(run, true, &month);
    if (ask_close_settled(run)) return;
    request.call = *run->call;
    request.month_day = month.month_day;
    (void)ask_close_emit_books_monthend_close(run->out, &request);
}

static void ask_close_not_closed(const ask_close_run *run, int32_t month_day, core_str_t reason) {
    const monthend_month_row *month = monthend_month_of(run->reads->months, month_day);
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.reopens = month == NULL ? 0u : month->reopens;
    answered.outcome = BOOKS_OUTCOME_REFUSED;
    answered.reason = BOOKS_MONTHEND_REJECT_NOT_CLOSED;
    answered.month_day = month_day;
    ask_close_answer(run, &answered, reason);
}

static core_str_t ask_close_reason(const ask_close_run *run) {
    static const char text[] = "reason: give 1 to 56 bytes of text without line breaks.";
    args_field field = {.name = "reason", .missing = "reason: required.", .wrong = text, .low = 1,
                        .high = BOOKS_REOPEN_NOTE_MAX};
    core_str_t reason = {NULL, 0};
    (void)argtext_printable(run->reader, &field, &reason);
    return reason;
}

void ask_close_reopen(const ask_close_run *run) {
    static const char *const names[] = {"month", "reason"};
    books_monthend_reopen request;
    ask_close_month month;
    core_str_t reason = {NULL, 0};
    memset(&request, 0, sizeof request);
    (void)ask_close_keys(run, names, 2);
    ask_close_month_of(run, true, &month);
    reason = ask_close_reason(run);
    if (ask_close_settled(run)) return;
    if (!monthend_month_closed(run->reads->months, month.month_day)) {
        ask_close_not_closed(run, month.month_day, reason);
        return;
    }
    request.call = *run->call;
    request.month_day = month.month_day;
    request.reason_len = (uint8_t)reason.len;
    memcpy(request.reason, reason.ptr, reason.len);
    (void)ask_close_emit_books_monthend_reopen(run->out, &request);
}
