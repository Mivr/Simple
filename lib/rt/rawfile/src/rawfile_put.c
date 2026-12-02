#include <stdint.h>
#include <string.h>

#include "lib/rt/rawfile/src/rawfile_internal.h"

static void put_frame(unsigned char *record, uint32_t size, uint16_t system, rawfile_type type) {
    rawfile_store32(record, 0);
    rawfile_store32(record + RAWFILE_SIZE_AT, size);
    rawfile_store16(record + RAWFILE_SYSTEM_AT, system);
    record[RAWFILE_TYPE_AT] = (unsigned char)type;
    record[RAWFILE_ZERO_AT] = 0;
}

static void put_head(unsigned char *into, const ev_head *head) {
    uint64_t time_bits;
    memcpy(&time_bits, &head->time_us, sizeof time_bits);
    rawfile_store32(into, head->len);
    rawfile_store16(into + 4, head->kind);
    rawfile_store16(into + 6, head->reserved);
    rawfile_store64(into + 8, head->seq);
    rawfile_store64(into + 16, head->cause);
    rawfile_store64(into + 24, time_bits);
}

static bool event_is_storable(const rawfile_event *event) {
    if (event->system == 0 || event->head.reserved != 0) return false;
    if (event->origin == NULL) return true;
    return event->origin->system != 0 && event->origin->system != event->system;
}

uint32_t rawfile_event_bytes(rawfile_type type, uint32_t len) {
    uint32_t padded;
    if (len > EV_MAX_PAYLOAD_BYTES) return 0;
    padded = (uint32_t)rawfile_round8(len);
    if (type == RAWFILE_EVENT) return RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + padded;
    if (type == RAWFILE_RECEIVED) return RAWFILE_RECEIVED_HEAD_AT + EV_HEAD_BYTES + padded;
    return 0;
}

uint32_t rawfile_put_event(unsigned char *place, uint32_t cap, const rawfile_event *event) {
    rawfile_type type;
    uint32_t size;
    if (!rawfile_aligned(place) || event == NULL || !event_is_storable(event)) return 0;
    type = event->origin == NULL ? RAWFILE_EVENT : RAWFILE_RECEIVED;
    size = rawfile_event_bytes(type, event->head.len);
    if (size == 0 || size > cap) return 0;
    memset(place, 0, size);
    put_frame(place, size, event->system, type);
    if (event->origin == NULL) {
        put_head(place + RAWFILE_EVENT_HEAD_AT, &event->head);
        return size;
    }
    rawfile_store32(place + RAWFILE_DETAIL_AT, event->origin->system);
    rawfile_store64(place + RAWFILE_ORIGIN_SEQ_AT, event->origin->seq);
    rawfile_store64(place + RAWFILE_ORIGIN_OFFSET_AT, event->origin->offset);
    put_head(place + RAWFILE_RECEIVED_HEAD_AT, &event->head);
    return size;
}

uint32_t rawfile_put_body(unsigned char *place, uint32_t cap, rawfile_type type, ev_bytes body) {
    uint64_t size = RAWFILE_BODY_AT + rawfile_round8(body.len);
    if (type != RAWFILE_OPEN && type != RAWFILE_IMPORT) return 0;
    if (!rawfile_aligned(place) || body.len > RAWFILE_MAX_BODY_BYTES || size > cap) return 0;
    if (body.bytes == NULL && body.len > 0) return 0;
    if (body.len > 0) memmove(place + RAWFILE_BODY_AT, body.bytes, body.len);
    memset(place + RAWFILE_BODY_AT + body.len, 0, (size_t)(size - RAWFILE_BODY_AT - body.len));
    put_frame(place, (uint32_t)size, 0, type);
    rawfile_store32(place + RAWFILE_DETAIL_AT, body.len);
    if (!rawfile_seal(place, cap)) return 0;
    return (uint32_t)size;
}

bool rawfile_seal(unsigned char *record, uint32_t cap) {
    uint32_t size;
    if (!rawfile_aligned(record) || cap < RAWFILE_FRAME_BYTES) return false;
    size = rawfile_load32(record + RAWFILE_SIZE_AT);
    if (size < RAWFILE_FRAME_BYTES || size % RAWFILE_ALIGN != 0 || size > cap) return false;
    rawfile_store32(record, rawfile_crc32c(record + RAWFILE_SIZE_AT, size - RAWFILE_SIZE_AT));
    return true;
}

void rawfile_put_commit(unsigned char *record, const rawfile_commit_fields *fields) {
    put_frame(record, RAWFILE_COMMIT_BYTES, 0, RAWFILE_COMMIT);
    rawfile_store32(record + RAWFILE_DETAIL_AT, 0);
    rawfile_store32(record + RAWFILE_GROUP_BYTES_AT, fields->group_bytes);
    rawfile_store32(record + RAWFILE_RECORDS_AT, fields->records);
    rawfile_store64(record + RAWFILE_GROUP_NUMBER_AT, fields->group_number);
    rawfile_store64(record + RAWFILE_COMMIT_VALUE_AT, fields->file_value);
    rawfile_store32(record, rawfile_crc32c(record + RAWFILE_SIZE_AT, RAWFILE_COMMIT_BYTES - RAWFILE_SIZE_AT));
}
