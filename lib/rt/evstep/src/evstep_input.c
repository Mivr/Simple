#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

uint32_t evstep_put_input(evstep_work *work, const evstep_input *input) {
    unsigned char *place = work->area->bytes + work->start;
    uint32_t room = work->area->cap - work->start;
    uint32_t payload_at = input->origin == NULL ? EVSTEP_EVENT_PAYLOAD_AT : EVSTEP_RECEIVED_PAYLOAD_AT;
    rawfile_event event = {.system = (uint16_t)(work->system + 1u), .origin = input->origin};
    uint32_t size;
    event.head = (ev_head){.len = input->head.len, .kind = input->head.kind, .reserved = 0,
                           .seq = input->head.seq, .cause = 0, .time_us = input->head.time_us};
    size = rawfile_put_event(place, room, &event);
    if (size == 0) return 0;
    if (input->head.len > 0) memcpy(place + payload_at, input->payload, input->head.len);
    return rawfile_seal(place, size) ? size : 0;
}
