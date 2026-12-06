#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/frame/src/convert_internal.h"

typedef enum record_verdict { RECORD_SOUND = 0, RECORD_TORN, RECORD_BROKEN } record_verdict;

static const unsigned char OLD_MAGIC[8] = {'D', 'L', 'O', 'G', '1', 0, 0, 0};

static convert_rc old_rc(ports_kfs_err_t err) {
    return err == PORTS_KFS_E_NOT_FOUND ? CONVERT_OLD_MISSING : CONVERT_OLD_IO;
}

static convert_rc old_size(convert *frame) {
    size_t bytes = 0;
    ports_kfs_t files = frame->config.old_files;
    ports_kfs_err_t err = files.ops->read_all(files.ctx, frame->config.old_name, NULL, 0, &bytes);
    if (err != PORTS_KFS_OK && err != PORTS_KFS_E_TOO_BIG) return old_rc(err);
    frame->reader.size = bytes;
    return CONVERT_OK;
}

static convert_rc old_read(convert *frame, uint64_t offset, uint32_t bytes) {
    size_t got = 0;
    ports_kfs_t files = frame->config.old_files;
    ports_kfs_err_t err = files.ops->read_at(files.ctx, frame->config.old_name, offset, frame->window, bytes, &got);
    if (err != PORTS_KFS_OK) return CONVERT_OLD_IO;
    return got == bytes ? CONVERT_OK : CONVERT_OLD_CORRUPT;
}

static bool header_sound(const unsigned char *header, uint64_t *first_seq) {
    *first_seq = convert_load(header + CONVERT_OLD_AT_FIRST_SEQ, 8);
    if (memcmp(header, OLD_MAGIC, sizeof OLD_MAGIC) != 0) return false;
    if (convert_load(header + CONVERT_OLD_AT_VERSION, 4) != CONVERT_OLD_VERSION) return false;
    if (convert_load(header + CONVERT_OLD_AT_RECORD_BYTES, 4) != CONVERT_OLD_RECORD_BYTES) return false;
    if (convert_load(header + CONVERT_OLD_AT_RESERVED, 4) != 0) return false;
    if (convert_load(header + CONVERT_OLD_AT_HEADER_CRC, 4) != rawfile_crc32c(header, CONVERT_OLD_AT_HEADER_CRC)) {
        return false;
    }
    return *first_seq != 0 && *first_seq != UINT64_MAX;
}

static convert_rc old_header(convert *frame) {
    convert_rc result = old_size(frame);
    if (result != CONVERT_OK) return result;
    if (frame->reader.size < CONVERT_OLD_HEADER_BYTES) return CONVERT_OLD_CORRUPT;
    result = old_read(frame, 0, CONVERT_OLD_HEADER_BYTES);
    if (result != CONVERT_OK) return result;
    if (!header_sound(frame->window, &frame->reader.next_seq)) return CONVERT_OLD_CORRUPT;
    return CONVERT_OK;
}

static record_verdict record_check(const unsigned char *record, uint64_t expected) {
    uint64_t seq = convert_load(record + CONVERT_OLD_AT_SEQ, 8);
    uint32_t crc = rawfile_crc32c(record, CONVERT_OLD_AT_CRC);
    bool trailer = convert_load(record + CONVERT_OLD_AT_CRC, 4) == crc &&
                   convert_load(record + CONVERT_OLD_AT_SEQ_LOW, 4) == (seq & UINT32_MAX);
    if (!trailer) return RECORD_TORN;
    return seq == expected && expected != UINT64_MAX ? RECORD_SOUND : RECORD_BROKEN;
}

static uint64_t record_offset(uint64_t index) {
    return CONVERT_OLD_HEADER_BYTES + index * CONVERT_OLD_RECORD_BYTES;
}

static convert_rc window_load(convert *frame, uint64_t first, uint64_t limit) {
    uint64_t left = limit - first;
    uint32_t records = left < CONVERT_OLD_WINDOW_RECORDS ? (uint32_t)left : CONVERT_OLD_WINDOW_RECORDS;
    frame->reader.window_first = first;
    frame->reader.window_records = 0;
    convert_rc result = old_read(frame, record_offset(first), records * CONVERT_OLD_RECORD_BYTES);
    if (result == CONVERT_OK) frame->reader.window_records = records;
    return result;
}

static convert_rc scan_claim(convert *frame, const unsigned char *record) {
    const convert_mapping *mapping;
    uint16_t type = (uint16_t)convert_load(record, 2);
    convert_rc result = convert_claimed(frame, type, &mapping);
    frame->report.old_type = type;
    frame->report.old_seq = frame->reader.next_seq;
    frame->reader.next_seq++;
    return result;
}

static convert_rc scan_one(convert *frame, uint64_t index, uint64_t whole, bool partial) {
    const unsigned char *record = frame->window + (index - frame->reader.window_first) * CONVERT_OLD_RECORD_BYTES;
    record_verdict verdict = record_check(record, frame->reader.next_seq);
    frame->report.old_offset = record_offset(index);
    if (verdict == RECORD_SOUND) return scan_claim(frame, record);
    if (verdict == RECORD_TORN && index + 1u == whole && !partial) {
        frame->reader.count = index;
        frame->report.old_torn_bytes = CONVERT_OLD_RECORD_BYTES;
        return CONVERT_OK;
    }
    return CONVERT_OLD_CORRUPT;
}

static convert_rc scan_records(convert *frame, uint64_t whole, bool partial) {
    convert_rc result = CONVERT_OK;
    for (uint64_t index = 0; index < frame->reader.count && result == CONVERT_OK; index++) {
        if (index == frame->reader.window_first + frame->reader.window_records) {
            result = window_load(frame, index, whole);
        }
        if (result == CONVERT_OK) result = scan_one(frame, index, whole, partial);
    }
    return result;
}

convert_rc convert_old_scan(convert *frame) {
    uint64_t body;
    uint64_t whole;
    uint64_t first_seq;
    convert_rc result = old_header(frame);
    if (result != CONVERT_OK) return result;
    first_seq = frame->reader.next_seq;
    body = frame->reader.size - CONVERT_OLD_HEADER_BYTES;
    whole = body / CONVERT_OLD_RECORD_BYTES;
    frame->reader.count = whole;
    frame->reader.window_first = 0;
    frame->reader.window_records = 0;
    frame->report.old_torn_bytes = body % CONVERT_OLD_RECORD_BYTES;
    result = scan_records(frame, whole, body % CONVERT_OLD_RECORD_BYTES != 0);
    frame->report.old_records = frame->reader.count;
    frame->reader.next_seq = first_seq;
    frame->reader.window_first = 0;
    frame->reader.window_records = 0;
    return result;
}

static void record_parse(const unsigned char *bytes, uint64_t offset, convert_old *record) {
    record->type = (uint16_t)convert_load(bytes, 2);
    record->version = bytes[2];
    record->flags = bytes[3];
    record->corr = (uint32_t)convert_load(bytes + CONVERT_OLD_AT_CORR, 4);
    record->seq = convert_load(bytes + CONVERT_OLD_AT_SEQ, 8);
    record->mono_ms = convert_load(bytes + CONVERT_OLD_AT_MONO, 8);
    record->offset = offset;
    memcpy(record->payload, bytes + CONVERT_OLD_AT_PAYLOAD, CONVERT_OLD_PAYLOAD_BYTES);
}

convert_rc convert_old_next(convert *frame, convert_old *record) {
    convert_reader *reader = &frame->reader;
    const unsigned char *bytes;
    convert_rc result = CONVERT_OK;
    if (reader->index == reader->window_first + reader->window_records) {
        result = window_load(frame, reader->index, reader->count);
    }
    if (result != CONVERT_OK) return result;
    bytes = frame->window + (reader->index - reader->window_first) * CONVERT_OLD_RECORD_BYTES;
    frame->report.old_offset = record_offset(reader->index);
    if (record_check(bytes, reader->next_seq) != RECORD_SOUND) return CONVERT_OLD_CORRUPT;
    record_parse(bytes, record_offset(reader->index), record);
    reader->next_seq++;
    reader->index++;
    return CONVERT_OK;
}
