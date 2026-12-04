#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/labourwatch/src/labourwatch_inner.h"

enum { LABOURWATCH_DIGITS_MAX = 10, LABOURWATCH_DECIMAL = 10, LABOURWATCH_MONTH_TEXT_BYTES = 7 };

void labourwatch_title_add(labourwatch_title *title, const char *text, uint32_t len) {
    uint32_t room = (uint32_t)sizeof title->text - title->len;
    uint32_t taken = len < room ? len : room;
    memcpy(title->text + title->len, text, taken);
    title->len += taken;
}

void labourwatch_title_number(labourwatch_title *title, uint32_t number) {
    char digits[LABOURWATCH_DIGITS_MAX];
    uint32_t count = 0;
    do {
        digits[LABOURWATCH_DIGITS_MAX - 1u - count] = (char)('0' + number % LABOURWATCH_DECIMAL);
        number /= LABOURWATCH_DECIMAL;
        count++;
    } while (number != 0 && count < LABOURWATCH_DIGITS_MAX);
    labourwatch_title_add(title, digits + LABOURWATCH_DIGITS_MAX - count, count);
}

void labourwatch_title_day(labourwatch_title *title, int32_t day) {
    char text[EUTIME_DAY_TEXT_BYTES];
    labourwatch_title_add(title, text, (uint32_t)eutime_day_to_text(day, text, sizeof text));
}

void labourwatch_title_month(labourwatch_title *title, int32_t month_day) {
    char text[LABOURWATCH_MONTH_TEXT_BYTES];
    labourwatch_title_add(title, text, (uint32_t)eutime_month_to_text(month_day, text, sizeof text));
}

void labourwatch_raise(ev_out *out, const labourwatch_pair *pair, int32_t night, const labourwatch_title *title) {
    notify_raise raise = {.kind = pair->kind, .title_bytes = (uint16_t)title->len, .night = night, .amount_cents = 0};
    unsigned char *tail;
    memcpy(raise.subject, pair->subject, sizeof raise.subject);
    tail = labourwatch_emit_notify_raise(out, &raise, title->len);
    if (tail == NULL) return;
    memcpy(tail, title->text, title->len);
    ev_commit(out);
}

void labourwatch_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    const labourwatch_raises *raises = labourwatch_read_raises(view);
    const labourwatch_pending *pending;
    staff_raise_refusal refused;
    (void)head;
    if (raises == NULL || event->origin_seq == 0u || event->origin_system != ev_view_system(view)) return;
    pending = labourwatch_pending_by_seq(raises, event->origin_seq);
    if (pending == NULL) return;
    memset(&refused, 0, sizeof refused);
    refused.kind = pending->pair.kind;
    memcpy(refused.subject, pending->pair.subject, sizeof refused.subject);
    (void)labourwatch_emit_raise_refused(out, &refused);
}
