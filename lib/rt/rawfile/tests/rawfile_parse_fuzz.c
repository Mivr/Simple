#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/rawfile/rawfile.h"

enum { RECORD_CAP = RAWFILE_MAX_RECORD_BYTES + 64, TEMPLATE_AT = 12 };

static _Alignas(8) unsigned char g_record[RECORD_CAP];
static _Alignas(8) unsigned char g_copy[RECORD_CAP];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t little32(const uint8_t *where) {
    return (uint32_t)where[0] | ((uint32_t)where[1] << 8) | ((uint32_t)where[2] << 16) | ((uint32_t)where[3] << 24);
}

static void store32(unsigned char *where, uint32_t value) {
    uint32_t index;
    for (index = 0; index < 4; index++) where[index] = (unsigned char)((value >> (8 * index)) & 0xFFu);
}

static uint32_t template_record(const uint8_t *data, size_t size) {
    rawfile_origin origin = {(uint16_t)(1 + data[2] % 3), little32(data + 4), 64, 0};
    rawfile_event event;
    uint32_t len = little32(data + 4) % 300;
    uint32_t payload_at;
    uint32_t made;
    memset(&event, 0, sizeof event);
    event.system = (uint16_t)(1 + data[1] % 2);
    event.origin = (data[1] & 4) != 0 ? &origin : NULL;
    event.head.len = len;
    event.head.seq = little32(data + 8);
    made = rawfile_put_event(g_record, RECORD_CAP, &event);
    if (made == 0) return 0;
    payload_at = event.origin != NULL ? 64 : 48;
    memcpy(g_record + payload_at, data + TEMPLATE_AT, len < size - TEMPLATE_AT ? len : size - TEMPLATE_AT);
    if ((data[3] & 1) != 0) store32(g_record + payload_at - EV_HEAD_BYTES, little32(data + 8));
    if ((data[3] & 2) != 0) store32(g_record + 4, little32(data + 4) & ~7u);
    if (!rawfile_seal(g_record, RECORD_CAP)) return made;
    if ((data[3] & 4) != 0) g_record[data[9] % made] ^= data[10];
    return (data[3] & 8) != 0 ? RECORD_CAP : made;
}

static void require_same_event(const rawfile_record *record) {
    rawfile_event event;
    uint32_t head_at = record->type == RAWFILE_RECEIVED ? RAWFILE_RECEIVED_HEAD_AT : RAWFILE_EVENT_HEAD_AT;
    event.system = record->system;
    event.origin = record->type == RAWFILE_RECEIVED ? &record->origin : NULL;
    event.head = record->head;
    require(rawfile_put_event(g_copy, RECORD_CAP, &event) == record->size);
    require(record->payload == record->bytes + head_at + EV_HEAD_BYTES);
    memcpy(g_copy + head_at + EV_HEAD_BYTES, record->payload, record->head.len);
    require(rawfile_seal(g_copy, record->size));
    require(memcmp(g_copy, record->bytes, record->size) == 0);
}

static void require_same_body(const rawfile_record *record) {
    ev_bytes body = {record->body, record->body_bytes, 0};
    require(record->body == record->bytes + 16);
    require(rawfile_put_body(g_copy, RECORD_CAP, record->type, body) == record->size);
    require(memcmp(g_copy, record->bytes, record->size) == 0);
}

static void require_rebuilds(const rawfile_record *record) {
    if (record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED) {
        require_same_event(record);
        return;
    }
    if (record->type == RAWFILE_COMMIT) {
        require(record->size == 40 && record->body == g_record + 16 && record->body_bytes == 24);
        return;
    }
    require(record->type == RAWFILE_OPEN || record->type == RAWFILE_IMPORT);
    require_same_body(record);
}

static void require_consistent(const rawfile_record *record, uint32_t available) {
    rawfile_record again;
    require(record->size >= 16 && record->size % 8 == 0 && record->size <= available);
    require(record->bytes == g_record && record->offset == 4096 && record->group == 4096);
    require(little32(g_record) == rawfile_crc32c(g_record + 4, record->size - 4));
    require(!rawfile_parse(g_record, record->size - 8, 4096, &again));
    require_rebuilds(record);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    rawfile_record record;
    uint32_t available;
    if (size < TEMPLATE_AT || size > RECORD_CAP) return 0;
    memset(g_record, 0, sizeof g_record);
    if (data[0] & 1) {
        memcpy(g_record, data, size);
        available = (uint32_t)size;
    } else {
        available = template_record(data, size);
    }
    if (rawfile_parse(g_record, available, 4096, &record)) require_consistent(&record, available);
    return 0;
}
