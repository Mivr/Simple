#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_report/src/view_report_glue.h"

enum { MICROSECONDS = 1000000 };

static bool months_hold(int32_t first_month, int32_t last_month) {
    int32_t month = first_month;
    int counted = 1;
    if (last_month < first_month) return false;
    while (month < last_month && counted <= VIEW_REPORT_MONTHS_MAX) {
        month = eutime_month_next(month);
        counted++;
    }
    return counted <= VIEW_REPORT_MONTHS_MAX;
}

static bool day_holds(int32_t day) {
    return day >= VIEW_REPORT_DAY_MIN && day <= VIEW_REPORT_DAY_MAX;
}

bool view_report_range_of(const view_report_subject *subject, view_report_range *range) {
    int32_t from = subject->answered->from_day;
    int32_t last = subject->answered->to_day;
    if (from == 0 && last == 0) {
        range->first_month = eutime_month_first(subject->today);
        range->last_month = range->first_month;
        range->from_day = range->first_month;
        range->to_day = eutime_month_next(range->first_month) - 1;
        return true;
    }
    if (!day_holds(from) || !day_holds(last)) return false;
    range->first_month = from;
    range->last_month = eutime_month_first(last);
    range->from_day = from;
    range->to_day = last;
    if (eutime_month_first(from) != from || eutime_month_next(range->last_month) - 1 != last) return false;
    return months_hold(range->first_month, range->last_month);
}

bool view_report_nights_of(const view_report_subject *subject, view_report_range *range) {
    int32_t from = subject->answered->from_day;
    int32_t last = subject->answered->to_day;
    range->first_month = 0;
    range->last_month = 0;
    if (from == 0 && last == 0) {
        range->from_day = subject->tonight - VIEW_REPORT_DEFAULT_NIGHTS;
        range->to_day = subject->tonight - 1;
        return true;
    }
    range->from_day = from;
    range->to_day = last == 0 ? from : last;
    if (!day_holds(from) || !day_holds(range->to_day)) return false;
    return range->to_day >= from && range->to_day - from < VIEW_REPORT_NIGHTS_MAX;
}

static view_report_plan broken_plan(void) {
    return (view_report_plan){.fill = view_report_fill_broken, .is_error = 1};
}

static bool state_holds(const view_report_subject *subject) {
    return subject->book != NULL && subject->roster != NULL && subject->calendar != NULL && subject->people != NULL &&
           subject->scratch != NULL;
}

static view_report_plan read_plan(const view_report_subject *subject) {
    view_report_range range;
    if (subject->answered->call.ticket.tool == STAFF_TOOL_GET_LABOUR_REPORT) {
        if (!view_report_range_of(subject, &range)) return broken_plan();
        return (view_report_plan){.fill = view_report_fill_report};
    }
    if (!view_report_nights_of(subject, &range)) return broken_plan();
    return (view_report_plan){.fill = view_report_fill_coverage};
}

view_report_plan view_report_plan_for(const view_report_subject *subject, uint32_t tail_bytes) {
    const staff_answered_report *event = subject->answered;
    uint16_t tool = event->call.ticket.tool;
    if (event->text_bytes != tail_bytes) return broken_plan();
    if (tool != STAFF_TOOL_GET_LABOUR_REPORT && tool != STAFF_TOOL_GET_STAFF_COVERAGE) return broken_plan();
    if (!state_holds(subject) || event->outcome > STAFF_OUTCOME_BAD_ARGUMENTS) return broken_plan();
    if (event->outcome == STAFF_OUTCOME_BAD_ARGUMENTS && tail_bytes > 0u) {
        return (view_report_plan){.fill = view_report_fill_bad_arguments, .is_error = 1};
    }
    if (event->outcome != STAFF_OUTCOME_READ) return broken_plan();
    return read_plan(subject);
}

void view_report_fill_bad_arguments(rows *builder, const void *subject) {
    const view_report_subject *view_subject = subject;
    rows_begin(builder, VIEW_REPORT_SHAPE_TEXT);
    rows_text_masked(builder, VIEW_REPORT_KEY_TEXT, view_subject->text, ROWS_MASK_QUESTION);
    rows_literal(builder, "\n");
}

void view_report_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, VIEW_REPORT_SHAPE_TEXT);
    rows_literal(builder, "the labour tools are not available.\n");
}

static int64_t seconds_of(int64_t time_us) {
    if (time_us == INT64_MIN) return 0;
    return view_report_clamp_utc(time_us / MICROSECONDS);
}

static void open_time(view_report_subject *subject, const ev_head *head) {
    subject->now_utc = seconds_of(head->time_us);
    subject->today = eutime_local_day(subject->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    subject->tonight = eutime_night(subject->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
}

static void open_scratch(view_report_subject *subject, ev_out *out) {
    uint32_t scratch_bytes = 0;
    void *scratch = ev_scratch(out, &scratch_bytes);
    subject->scratch = scratch != NULL && scratch_bytes == sizeof(view_report_scratch) ? scratch : NULL;
    if (subject->scratch == NULL) return;
    subject->scratch->findings_ready = 0;
    subject->scratch->nights_ready = 0;
}

void view_report_open(view_report_subject *subject, const ev_view *view, const ev_head *head, ev_out *out) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    subject->book = view_report_read_book(view);
    subject->roster = view_report_read_roster(view);
    subject->calendar = view_report_read_calendar(view);
    subject->people = view_report_read_people(view);
    subject->money = view_report_read_money(view);
    open_scratch(subject, out);
    subject->reader = (shifts_reader){.roster = subject->roster, .calendar = subject->calendar};
    subject->world = (contracts_world){.book = subject->book, .reader = &subject->reader};
    subject->text = (core_str_t){.ptr = (const char *)tail, .len = tail_bytes};
    open_time(subject, head);
}

void view_report_on_answered(const ev_view *view, const ev_head *head, const staff_answered_report *event, ev_out *out) {
    view_report_subject subject = {.answered = event};
    view_report_plan plan;
    rows_reply reply;
    call_reply fixed = {0};
    unsigned char *reply_tail;
    uint32_t bytes;
    view_report_open(&subject, view, head, out);
    plan = view_report_plan_for(&subject, (uint32_t)subject.text.len);
    reply = (rows_reply){.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    reply_tail = view_report_emit_call_reply(out, &fixed, bytes);
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
