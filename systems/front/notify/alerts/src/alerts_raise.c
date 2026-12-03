#include <stdbool.h>
#include <stdint.h>

#include "systems/front/notify/alerts/src/alerts_glue.h"

static void alerts_raise_valid(ev_out *out, const alerts_list *list, const notify_raise *event, core_str_t title) {
    uint32_t existing = alerts_index_find(list, event->kind, event->subject);
    const alerts_record *record = alerts_get(list, existing);
    if (existing != 0u && alerts_record_fits(record)) {
        (void)alerts_say_existing(out, record);
    } else if (existing != 0u) {
        (void)alerts_say_new(out, event, title);
    } else if (alerts_count(list) >= NOTIFY_CAP) {
        (void)alerts_reject(out, event, NOTIFY_REJECT_LIST_FULL);
    } else {
        (void)alerts_say_new(out, event, title);
    }
}

void alerts_on_raise(const ev_view *view, const ev_head *head, const notify_raise *event, ev_out *out) {
    const alerts_list *list = alerts_read_list(view);
    alerts_fields fields = {.kind = event->kind, .night = event->night, .subject = event->subject,
                            .title = alerts_view_text(view, event->title_bytes)};
    (void)head;
    if (list == NULL || event->kind < NOTIFY_KIND_FIRST || event->kind > NOTIFY_KIND_LAST) return;
    if (alerts_fields_problem(&fields) != 0u) {
        (void)alerts_reject(out, event, NOTIFY_REJECT_BAD_FIELD);
        return;
    }
    alerts_raise_valid(out, list, event, fields.title);
}
