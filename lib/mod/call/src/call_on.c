#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/call/src/call_glue.h"

static bool call_address_is_own(const ev_view *view, const call_request *event) {
    uint32_t system = event->address.system;
    uint32_t slot = event->address.slot;
    if (system < 1u || system > CALL_SYSTEM_MAX || slot < 1u || slot > CALL_SLOT_MAX) return false;
    return system == ev_view_system(view) && slot * EV_SCOPE_KINDS == ev_view_base(view);
}

static bool call_start_is_own(const ev_view *view, const call_request *event) {
    const call_starts *own = call_read_starts(view);
    return own != NULL && own->value == event->starts;
}

static bool call_ticket_holds(const call_request *event) {
    const call_ticket *ticket = &event->ticket;
    if (ticket->tool > CALL_TOOL_MAX || ticket->reserved != 0u) return false;
    return ticket->caller >= CALL_CALLER_PERSON && ticket->caller <= CALL_CALLER_LOGGED;
}

static bool call_tail_holds(const ev_view *view, const call_request *event, const unsigned char **tail) {
    uint32_t bytes = 0;
    *tail = ev_view_tail(view, &bytes);
    if (bytes != event->args_bytes || bytes > CALL_ARGS_MAX) return false;
    return bytes == 0u || *tail != NULL;
}

void call_on_request(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    const unsigned char *tail = NULL;
    unsigned char *copy;
    (void)head;
    if (!call_address_is_own(view, event) || !call_start_is_own(view, event)) return;
    if (!call_ticket_holds(event) || !call_tail_holds(view, event, &tail)) return;
    copy = call_emit_asked(out, event, event->args_bytes);
    if (copy == NULL) return;
    if (event->args_bytes > 0u) memcpy(copy, tail, event->args_bytes);
    ev_commit(out);
}
