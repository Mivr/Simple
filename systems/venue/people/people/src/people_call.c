#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/people/people/src/people_glue.h"

bool people_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

bool people_split(const ev_view *view, uint32_t first_bytes, uint32_t second_bytes, people_texts *texts) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes != first_bytes + second_bytes || (tail == NULL && tail_bytes != 0u)) return false;
    *texts = (people_texts){{NULL, 0}, {NULL, 0}};
    if (tail == NULL) return true;
    texts->first = (core_str_t){(const char *)tail, first_bytes};
    texts->second = (core_str_t){(const char *)tail + first_bytes, second_bytes};
    return true;
}

bool people_texts_fit(uint32_t name_bytes, uint32_t email_bytes) {
    return name_bytes <= PEOPLE_NAME_MAX && email_bytes <= PEOPLE_EMAIL_MAX;
}
