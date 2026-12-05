#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/view_card/src/view_card_glue.h"

static view_card_plan view_card_broken(void) {
    return (view_card_plan){.fill = view_card_fill_broken, .is_error = 1};
}

static bool view_card_day_ok(int32_t day) {
    return day >= BANK_DAY_MIN && day <= BANK_DAY_MAX;
}

static bool view_card_card_query_ok(const bank_answered_card *answered) {
    int64_t nights = (int64_t)answered->to_day - answered->from_day + 1;
    if (answered->night != 0) return view_card_day_ok(answered->night);
    if (!view_card_day_ok(answered->from_day) || !view_card_day_ok(answered->to_day)) return false;
    return nights >= 1 && nights <= VIEW_CARD_RANGE_NIGHTS;
}

static bool view_card_wallet_query_ok(const bank_answered_card *answered) {
    if (answered->dates_given > BANK_DATES_ALL || answered->include_archived > 1u) return false;
    if (!view_card_day_ok(answered->from_day) || !view_card_day_ok(answered->to_day)) return false;
    return answered->to_day >= answered->from_day;
}

static bool view_card_readable(const view_card_subject *subject) {
    const bank_answered_card *answered = subject->answered;
    if (subject->bank == NULL || subject->sales == NULL || subject->wallet == NULL || subject->scratch == NULL) return false;
    if (answered->call.ticket.tool == VIEW_CARD_TOOL_WALLET) return view_card_wallet_query_ok(answered);
    return view_card_card_query_ok(answered);
}

static view_card_plan view_card_text_plan(const bank_answered_card *answered, uint32_t tail_bytes) {
    if (tail_bytes == 0) return view_card_broken();
    if (answered->outcome == BANK_OUTCOME_BAD_ARGUMENTS) {
        return (view_card_plan){.fill = view_card_fill_bad_arguments, .is_error = 1};
    }
    return (view_card_plan){.fill = view_card_fill_internal, .is_error = 1};
}

view_card_plan view_card_plan_for(const view_card_subject *subject, uint32_t tail_bytes) {
    const bank_answered_card *answered = subject->answered;
    uint16_t tool = answered->call.ticket.tool;
    if (answered->text_bytes != tail_bytes || tool > VIEW_CARD_TOOL_WALLET) return view_card_broken();
    if (answered->outcome == BANK_OUTCOME_BAD_ARGUMENTS || answered->outcome == BANK_OUTCOME_BROKEN) {
        return view_card_text_plan(answered, tail_bytes);
    }
    if (answered->outcome != BANK_OUTCOME_READ || tail_bytes != 0 || !view_card_readable(subject)) return view_card_broken();
    return (view_card_plan){.fill = tool == VIEW_CARD_TOOL_WALLET ? view_card_fill_wallet : view_card_fill_card};
}

int32_t view_card_tonight_of(int64_t time_us) {
    int64_t seconds = time_us == INT64_MIN ? 0 : time_us / VIEW_CARD_MICROSECONDS;
    return eutime_night(seconds, VIEW_CARD_UTC_OFFSET_S);
}

static view_card_subject view_card_subject_of(const ev_view *view, const bank_answered_card *event, int64_t time_us,
                                              ev_out *out) {
    uint32_t tail_bytes = 0;
    uint32_t scratch_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    void *scratch = ev_scratch(out, &scratch_bytes);
    view_card_subject subject = {.answered = event,
                                 .bank = view_card_read_bank(view),
                                 .sales = view_card_read_sales(view),
                                 .wallet = view_card_read_wallet(view),
                                 .text = {.ptr = (const char *)tail, .len = tail_bytes},
                                 .tonight = view_card_tonight_of(time_us)};
    if (scratch != NULL && scratch_bytes == sizeof(view_card_scratch)) subject.scratch = scratch;
    return subject;
}

void view_card_on_answered(const ev_view *view, const ev_head *head, const bank_answered_card *event, ev_out *out) {
    view_card_subject subject = view_card_subject_of(view, event, head->time_us, out);
    view_card_plan plan = view_card_plan_for(&subject, (uint32_t)subject.text.len);
    rows_reply reply = {.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *reply_tail = view_card_emit_call_reply(out, &fixed, bytes);
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
