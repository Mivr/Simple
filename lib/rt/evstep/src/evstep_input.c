#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

static void store_size(unsigned char *place, uint32_t size) {
    memcpy(place + EVSTEP_SIZE_AT, &size, sizeof size);
}

static uint32_t put_frame(evstep_work *work, const evstep_input *input, uint32_t cap) {
    unsigned char *place = work->area->bytes + work->start;
    rawfile_event event = {.system = (uint16_t)(work->system + 1u), .origin = input->origin};
    event.head = (ev_head){.len = input->head.len, .kind = input->head.kind, .reserved = 0,
                           .seq = input->head.seq, .cause = 0, .time_us = input->head.time_us};
    return rawfile_put_event(place, cap, &event);
}

uint32_t evstep_running_bytes(const evstep_input *input, bool by_reference) {
    rawfile_type type = input->origin == NULL ? RAWFILE_EVENT : RAWFILE_RECEIVED;
    uint32_t size = rawfile_event_bytes(type, input->head.len);
    if (!by_reference || input->origin == NULL || size == 0) return size;
    return size < RAWFILE_REFERENCE_BYTES ? RAWFILE_REFERENCE_BYTES : size;
}

uint32_t evstep_put_input(evstep_work *work, const evstep_input *input) {
    unsigned char *place = work->area->bytes + work->start;
    uint32_t payload_at = input->origin == NULL ? EVSTEP_EVENT_PAYLOAD_AT : EVSTEP_RECEIVED_PAYLOAD_AT;
    uint32_t running = evstep_running_bytes(input, work->by_reference);
    uint32_t size;
    if (running == 0 || running > work->area->cap - work->start) return 0;
    size = put_frame(work, input, running);
    if (size == 0) return 0;
    if (running > size) {
        memset(place + size, 0, running - size);
        store_size(place, running);
    }
    if (input->head.len > 0) memcpy(place + payload_at, input->payload, input->head.len);
    return rawfile_seal(place, running) ? running : 0;
}

static uint32_t put_reference(evstep_work *work, const evstep_input *input) {
    unsigned char *place = work->area->bytes + work->start;
    uint32_t origin_crc = input->origin->crc;
    uint32_t after_crc = EVSTEP_REFERENCE_CRC_AT + (uint32_t)sizeof origin_crc;
    if (put_frame(work, input, work->area->cap - work->start) == 0) return 0;
    store_size(place, RAWFILE_REFERENCE_BYTES);
    memcpy(place + EVSTEP_REFERENCE_CRC_AT, &origin_crc, sizeof origin_crc);
    memset(place + after_crc, 0, RAWFILE_REFERENCE_BYTES - after_crc);
    return rawfile_seal(place, RAWFILE_REFERENCE_BYTES) ? RAWFILE_REFERENCE_BYTES : 0;
}

uint32_t evstep_put_stored(evstep_work *work, const evstep_input *input) {
    if (!work->by_reference || input->origin == NULL) return evstep_put_input(work, input);
    return put_reference(work, input);
}

bool evstep_running_holds(const evstep_work *work) {
    const unsigned char *place = work->area->bytes + work->start;
    uint32_t sealed;
    uint32_t size;
    memcpy(&sealed, place, sizeof sealed);
    memcpy(&size, place + EVSTEP_SIZE_AT, sizeof size);
    if (size != work->running) return false;
    return rawfile_crc32c(place + EVSTEP_SIZE_AT, work->running - EVSTEP_SIZE_AT) == sealed;
}

void evstep_compact(evstep_work *work, const evstep_input *input) {
    unsigned char *step = work->area->bytes + work->start;
    uint32_t outputs = work->end - work->start - work->running;
    uint32_t end = work->start + RAWFILE_REFERENCE_BYTES + outputs;
    put_reference(work, input);
    memmove(step + RAWFILE_REFERENCE_BYTES, step + work->running, outputs);
    if (work->end > end) memset(work->area->bytes + end, 0, work->end - end);
    work->end = end;
}
