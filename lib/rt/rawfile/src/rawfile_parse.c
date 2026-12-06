#include <stdint.h>
#include <string.h>

#include "lib/rt/rawfile/src/rawfile_internal.h"

static ev_head head_from(const unsigned char *bytes) {
    ev_head head;
    uint64_t time_bits = rawfile_load64(bytes + 24);
    head.len = rawfile_load32(bytes);
    head.kind = rawfile_load16(bytes + 4);
    head.reserved = rawfile_load16(bytes + 6);
    head.seq = rawfile_load64(bytes + 8);
    head.cause = rawfile_load64(bytes + 16);
    memcpy(&head.time_us, &time_bits, sizeof head.time_us);
    return head;
}

static bool frame_fits(const unsigned char *bytes, uint32_t available) {
    uint32_t size;
    if (!rawfile_aligned(bytes) || available < RAWFILE_FRAME_BYTES) return false;
    size = rawfile_load32(bytes + RAWFILE_SIZE_AT);
    if (size < RAWFILE_FRAME_BYTES || size % RAWFILE_ALIGN != 0) return false;
    if (size > RAWFILE_MAX_RECORD_BYTES || size > available) return false;
    return bytes[RAWFILE_ZERO_AT] == 0 && bytes[RAWFILE_TYPE_AT] >= RAWFILE_EVENT &&
           bytes[RAWFILE_TYPE_AT] <= RAWFILE_IMPORT;
}

static bool decode_head(const unsigned char *bytes, rawfile_record *record, uint32_t head_offset) {
    uint64_t end;
    if (record->system == 0 || record->size < head_offset + EV_HEAD_BYTES) return false;
    record->head = head_from(bytes + head_offset);
    if (record->head.reserved != 0 || record->head.len > EV_MAX_PAYLOAD_BYTES) return false;
    end = (uint64_t)head_offset + EV_HEAD_BYTES + record->head.len;
    if (record->size != (uint64_t)head_offset + EV_HEAD_BYTES + rawfile_round8(record->head.len)) return false;
    record->payload = bytes + head_offset + EV_HEAD_BYTES;
    return rawfile_all_zero(bytes, end, record->size);
}

static bool decode_received(const unsigned char *bytes, rawfile_record *record, uint32_t detail) {
    if (detail == 0 || detail > UINT16_MAX || detail == record->system) return false;
    if (record->size < RAWFILE_RECEIVED_HEAD_AT) return false;
    record->origin.system = (uint16_t)detail;
    record->origin.seq = rawfile_load64(bytes + RAWFILE_ORIGIN_SEQ_AT);
    record->origin.offset = rawfile_load64(bytes + RAWFILE_ORIGIN_OFFSET_AT);
    return decode_head(bytes, record, RAWFILE_RECEIVED_HEAD_AT);
}

static bool decode_body(const unsigned char *bytes, rawfile_record *record, uint32_t detail) {
    if (record->system != 0 || detail > RAWFILE_MAX_BODY_BYTES) return false;
    if (record->size != RAWFILE_BODY_AT + rawfile_round8(detail)) return false;
    record->body = bytes + RAWFILE_BODY_AT;
    record->body_bytes = detail;
    return rawfile_all_zero(bytes, (uint64_t)RAWFILE_BODY_AT + detail, record->size);
}

static bool decode_commit(const unsigned char *bytes, rawfile_record *record, uint32_t detail) {
    if (record->system != 0 || detail != 0 || record->size != RAWFILE_COMMIT_BYTES) return false;
    record->body = bytes + RAWFILE_BODY_AT;
    record->body_bytes = RAWFILE_COMMIT_BODY_BYTES;
    return true;
}

bool rawfile_decode(const unsigned char *bytes, uint32_t available, uint64_t offset, rawfile_record *record) {
    uint32_t detail;
    if (record == NULL || !frame_fits(bytes, available)) return false;
    memset(record, 0, sizeof *record);
    record->type = (rawfile_type)bytes[RAWFILE_TYPE_AT];
    record->system = rawfile_load16(bytes + RAWFILE_SYSTEM_AT);
    record->size = rawfile_load32(bytes + RAWFILE_SIZE_AT);
    record->crc = rawfile_load32(bytes);
    record->offset = offset;
    record->group = offset;
    record->bytes = bytes;
    detail = rawfile_load32(bytes + RAWFILE_DETAIL_AT);
    if (record->type == RAWFILE_EVENT) return detail == 0 && decode_head(bytes, record, RAWFILE_EVENT_HEAD_AT);
    if (record->type == RAWFILE_RECEIVED) return decode_received(bytes, record, detail);
    if (record->type == RAWFILE_COMMIT) return decode_commit(bytes, record, detail);
    return decode_body(bytes, record, detail);
}

bool rawfile_parse(const unsigned char *bytes, uint32_t available, uint64_t offset, rawfile_record *record) {
    if (!rawfile_decode(bytes, available, offset, record)) return false;
    return rawfile_load32(bytes) == rawfile_crc32c(bytes + RAWFILE_SIZE_AT, record->size - RAWFILE_SIZE_AT);
}

rawfile_commit_fields rawfile_commit_of(const rawfile_record *record) {
    rawfile_commit_fields fields;
    fields.group_bytes = rawfile_load32(record->bytes + RAWFILE_GROUP_BYTES_AT);
    fields.records = rawfile_load32(record->bytes + RAWFILE_RECORDS_AT);
    fields.group_number = rawfile_load64(record->bytes + RAWFILE_GROUP_NUMBER_AT);
    fields.file_value = rawfile_load64(record->bytes + RAWFILE_COMMIT_VALUE_AT);
    return fields;
}

bool rawfile_is_commit_frame(const unsigned char *bytes, uint32_t available, uint64_t value) {
    rawfile_record record;
    if (!rawfile_parse(bytes, available, 0, &record) || record.type != RAWFILE_COMMIT) return false;
    return rawfile_commit_of(&record).file_value == value;
}
