#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/invoices/view_files/src/view_files_glue.h"

static const rows_fill_fn view_files_fills[VIEW_FILES_TOOL_SUBMIT_READING + 1][INVOICES_OUTCOME_REFUSED + 1] = {
    [VIEW_FILES_TOOL_SUBMIT_FILE] = {[INVOICES_OUTCOME_DONE] = view_files_fill_file,
                                     [INVOICES_OUTCOME_REFUSED] = view_files_fill_file_refused},
    [VIEW_FILES_TOOL_LIST_FILES] = {[INVOICES_OUTCOME_READ] = view_files_fill_waiting},
    [VIEW_FILES_TOOL_SUBMIT_READING] = {[INVOICES_OUTCOME_DONE] = view_files_fill_reading,
                                        [INVOICES_OUTCOME_REFUSED] = view_files_fill_reading_refused},
};

static view_files_plan view_files_broken(void) {
    return (view_files_plan){.fill = view_files_fill_broken, .is_error = 1};
}

static bool view_files_bound(const view_files_subject *subject) {
    return subject->invoices != NULL && subject->ledger != NULL && subject->bank != NULL && subject->venue != NULL;
}

static view_files_plan view_files_arguments(const view_files_subject *subject) {
    const invoices_answered_files *answered = subject->answered;
    if (answered->outcome == INVOICES_OUTCOME_BAD_ARGUMENTS && answered->text_bytes > 0u &&
        answered->text_bytes <= INVOICES_ANSWERED_TEXT_MAX && answered->path_len == 0u && answered->drive_id_len == 0u) {
        return (view_files_plan){.fill = view_files_fill_bad_arguments, .is_error = 1};
    }
    return view_files_broken();
}

static view_files_plan view_files_known(const view_files_subject *subject) {
    const invoices_answered_files *answered = subject->answered;
    rows_fill_fn fill;
    if (answered->outcome > INVOICES_OUTCOME_REFUSED) return view_files_arguments(subject);
    fill = view_files_fills[answered->call.ticket.tool][answered->outcome];
    if (fill == NULL || !view_files_bound(subject) || !view_files_holds(subject)) return view_files_broken();
    return (view_files_plan){.fill = fill, .is_error = answered->outcome == INVOICES_OUTCOME_REFUSED ? 1u : 0u};
}

view_files_plan view_files_plan_for(const view_files_subject *subject, uint32_t tail_bytes) {
    const invoices_answered_files *answered = subject->answered;
    uint64_t parts = (uint64_t)answered->text_bytes + answered->path_len + answered->drive_id_len;
    if (answered->call.ticket.tool > VIEW_FILES_TOOL_SUBMIT_READING || parts != tail_bytes) return view_files_broken();
    if (answered->outcome < INVOICES_OUTCOME_READ || answered->outcome == INVOICES_OUTCOME_BROKEN) return view_files_broken();
    return view_files_known(subject);
}

static int32_t view_files_today_of(int64_t seconds) {
    const int64_t last = (int64_t)VIEW_FILES_LAST_DAY * VIEW_FILES_SECONDS_PER_DAY;
    int64_t clamped = seconds < 0 ? 0 : (seconds > last ? last : seconds);
    return eutime_local_day(clamped, MONEY_INVOICES_UTC_OFFSET_S);
}

static core_str_t view_files_part(const unsigned char *tail, uint32_t tail_bytes, uint32_t *used, uint32_t wanted) {
    uint32_t room = tail_bytes - *used;
    uint32_t taken = wanted < room ? wanted : room;
    core_str_t part = {.ptr = tail == NULL ? NULL : (const char *)tail + *used, .len = taken};
    *used += taken;
    return part;
}

static view_files_subject view_files_subject_of(const ev_view *view, const ev_head *head, const invoices_answered_files *event) {
    uint32_t tail_bytes = 0;
    uint32_t used = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    view_files_subject subject = {.answered = event, .invoices = view_files_read_invoices(view),
                                  .ledger = view_files_read_ledger(view), .bank = view_files_read_bank(view),
                                  .venue = view_files_read_venue(view)};
    subject.today = view_files_today_of(view_files_seconds_of(head->time_us));
    subject.text = view_files_part(tail, tail_bytes, &used, event->text_bytes);
    subject.path = view_files_part(tail, tail_bytes, &used, event->path_len);
    subject.drive_id = view_files_part(tail, tail_bytes, &used, event->drive_id_len);
    return subject;
}

void view_files_on_answered_files(const ev_view *view, const ev_head *head, const invoices_answered_files *event, ev_out *out) {
    view_files_subject subject = view_files_subject_of(view, head, event);
    uint32_t tail_bytes = 0;
    view_files_plan plan;
    rows_reply reply;
    call_reply fixed = {0};
    uint32_t bytes;
    unsigned char *reply_tail;
    if (event->call.ticket.tool > VIEW_FILES_TOOL_SUBMIT_READING) return;
    (void)ev_view_tail(view, &tail_bytes);
    plan = view_files_plan_for(&subject, tail_bytes);
    reply = (rows_reply){.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    reply_tail = view_files_emit_call_reply(out, &fixed, bytes);
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
