#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/requests/src/requests_glue.h"

bool requests_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

bool requests_split(const ev_view *view, uint32_t first_bytes, uint32_t second_bytes, requests_ask *ask) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    ask->first = (core_str_t){NULL, 0};
    ask->second = (core_str_t){NULL, 0};
    ask->split = 0;
    if ((uint64_t)tail_bytes != (uint64_t)first_bytes + second_bytes) return false;
    if (tail == NULL && tail_bytes != 0u) return false;
    ask->split = 1;
    if (tail == NULL) return true;
    ask->first = (core_str_t){(const char *)tail, first_bytes};
    ask->second = (core_str_t){(const char *)tail + first_bytes, second_bytes};
    return true;
}

void requests_start(requests_ask *ask, const ev_view *view, const ev_head *head, const call_request *call) {
    ask->call = call;
    ask->book = requests_read_book(view);
    ask->seconds = requests_seconds(head->time_us);
    ask->split = 0;
    ask->first = (core_str_t){NULL, 0};
    ask->second = (core_str_t){NULL, 0};
}
