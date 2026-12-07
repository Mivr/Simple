#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/front/notify/catalog/notify_catalog.h"
#include "tools/convert/front/tests/front_direct_kit.h"
#include "tools/convert/front/tests/front_kit.h"

enum { AREA_BYTES = 1048576, LOG_HEADER = 32, RECORD_BYTES = 104, PAYLOAD_AT = 24 };

static convert frame;
static convert_mapping row;
static _Alignas(16) unsigned char area[AREA_BYTES];
static bool ready;

static uint64_t load(const unsigned char *bytes, uint32_t count) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < count; index++) value |= (uint64_t)bytes[index] << (8u * index);
    return value;
}

static void prepare(const ev_application *application) {
    if (!ready) {
        for (uint32_t system = 0; system < EV_MAX_SYSTEMS; system++) frame.call_kind[system] = EV_NO_KIND;
        frame.call_kind[0] = NOTIFY_IMPORTED_CALL;
        frame.config.application = application;
        frame.config.group_bytes = AREA_BYTES;
        frame.config.mappings = &row;
        frame.config.mapping_count = 1;
        frame.group = area;
        frame.area_bytes = AREA_BYTES;
        ready = true;
    }
    row = front_convert_mapping(&convert_front_kit_front);
    memset(area, 0, frame.group_used);
    frame.group_used = 0;
    frame.failure = CONVERT_OK;
    memset(&frame.report, 0, sizeof frame.report);
    memset(&frame.run, 0, sizeof frame.run);
    memset(frame.next_seq, 0, sizeof frame.next_seq);
    memset(frame.last_time, 0, sizeof frame.last_time);
}

static convert_old old_of(const unsigned char *bytes, uint64_t offset) {
    convert_old old;
    memset(&old, 0, sizeof old);
    old.type = (uint16_t)load(bytes, 2);
    old.version = bytes[2];
    old.flags = bytes[3];
    old.corr = (uint32_t)load(bytes + 4, 4);
    old.seq = load(bytes + 8, 8);
    old.mono_ms = load(bytes + 16, 8);
    old.offset = offset;
    memcpy(old.payload, bytes + PAYLOAD_AT, sizeof old.payload);
    return old;
}

static convert_rc end_run(void) {
    convert_rc result = CONVERT_OK;
    if (!frame.run.open) return CONVERT_OK;
    result = row.flush(row.context, &frame);
    frame.run.open = false;
    return result != CONVERT_OK ? result : frame.failure;
}

static convert_rc take_call(const convert_old *old) {
    int64_t now = (int64_t)load(old->payload + 8, 8);
    if (frame.run.records != 1u || old->corr != (uint32_t)old->seq) return CONVERT_CALL;
    if (now > INT64_MAX / CONVERT_MICROS || now < INT64_MIN / CONVERT_MICROS) return CONVERT_TIME;
    frame.run.call.person = (uint32_t)load(old->payload, 4);
    frame.run.call.toolset = (uint16_t)load(old->payload + 4, 2);
    frame.run.call.tool = (uint16_t)load(old->payload + 6, 2);
    frame.run.call_time = now * CONVERT_MICROS;
    frame.run.called = true;
    return CONVERT_OK;
}

static convert_rc one(const convert_old *old) {
    convert_rc result;
    if (!frame.run.open || old->corr != frame.run.corr) {
        result = end_run();
        if (result != CONVERT_OK) return result;
        memset(&frame.run, 0, sizeof frame.run);
        frame.run.open = true;
        frame.run.corr = old->corr;
        frame.run.splittable = old->corr == 0;
    }
    frame.report.old_type = old->type;
    frame.run.records++;
    if (old->type == CONVERT_OLD_CALLED) return take_call(old);
    result = row.record(row.context, old, &frame);
    return result != CONVERT_OK ? result : frame.failure;
}

convert_rc convert_front_kit_direct_convert(const ev_application *application, convert_report *report) {
    uint64_t size = 0;
    const unsigned char *log = convert_front_kit_log_bytes(&size);
    convert_rc result = CONVERT_OK;
    prepare(application);
    for (uint64_t place = LOG_HEADER; place + RECORD_BYTES <= size && result == CONVERT_OK; place += RECORD_BYTES) {
        convert_old old = old_of(log + place, place);
        result = one(&old);
    }
    if (result == CONVERT_OK) result = end_run();
    *report = frame.report;
    return result;
}

static void copy_record(kit_record *into, const rawfile_record *record) {
    const unsigned char *bytes = record->payload != NULL ? record->payload : record->body;
    uint32_t count = record->payload != NULL ? record->head.len : record->body_bytes;
    memset(into, 0, sizeof *into);
    into->type = record->type;
    into->system = record->system;
    into->group = record->group;
    into->head = record->head;
    into->bytes = count;
    if (bytes != NULL) memcpy(into->copy, bytes, count < KIT_COPY_BYTES ? count : KIT_COPY_BYTES);
}

int convert_front_kit_direct_read(void) {
    uint32_t position = 0;
    int count = 0;
    memset(convert_front_kit_records, 0, sizeof convert_front_kit_records);
    while (position < frame.group_used) {
        rawfile_record record;
        if (count >= KIT_RECORDS || !rawfile_parse(area + position, frame.group_used - position, 0, &record)) return -1;
        copy_record(&convert_front_kit_records[count], &record);
        count++;
        position += record.size;
    }
    return count;
}
