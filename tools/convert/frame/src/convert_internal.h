#ifndef TOOLS_CONVERT_FRAME_SRC_CONVERT_INTERNAL_H
#define TOOLS_CONVERT_FRAME_SRC_CONVERT_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/convert/frame/convert.h"

enum {
    CONVERT_ALIGN = 8,
    CONVERT_OLD_VERSION = 1,
    CONVERT_OLD_AT_VERSION = 8,
    CONVERT_OLD_AT_RECORD_BYTES = 12,
    CONVERT_OLD_AT_FIRST_SEQ = 16,
    CONVERT_OLD_AT_RESERVED = 24,
    CONVERT_OLD_AT_HEADER_CRC = 28,
    CONVERT_OLD_AT_CORR = 4,
    CONVERT_OLD_AT_SEQ = 8,
    CONVERT_OLD_AT_MONO = 16,
    CONVERT_OLD_AT_PAYLOAD = 24,
    CONVERT_OLD_AT_CRC = 96,
    CONVERT_OLD_AT_SEQ_LOW = 100,
    CONVERT_CALLED_AT_NOW = 8,
    CONVERT_IMPORT_HEAD_BYTES = 8,
    CONVERT_IMPORT_ENDED = 2,
    CONVERT_SEQ_BYTES = 8
};

typedef struct convert_item {
    uint16_t system;
    uint16_t kind;
    const ev_entry *entry;
    const unsigned char *payload;
    uint32_t len;
    int64_t time;
    uint64_t cause;
} convert_item;

uint64_t convert_load(const unsigned char *bytes, uint32_t count);
void convert_store(unsigned char *bytes, uint64_t value, uint32_t count);
size_t convert_round8(size_t bytes);
convert_rc convert_fail(convert *frame, convert_rc result);

convert_rc convert_old_scan(convert *frame);
convert_rc convert_old_next(convert *frame, convert_old *record);

convert_rc convert_setup(convert *frame, const convert_config *config);
convert_rc convert_name_pick(convert *frame);
convert_rc convert_name_free(const convert *frame, core_str_t name);
core_str_t convert_temporary(const convert *frame);

convert_rc convert_check(convert *frame, const convert_item *item);
convert_rc convert_time_of(convert *frame, int64_t seconds, int64_t *micros);

convert_rc convert_put(convert *frame, const convert_item *item, ev_head *written);
convert_rc convert_close_group(convert *frame);
convert_rc convert_commit(convert *frame);

convert_rc convert_claimed(const convert *frame, uint16_t type, const convert_mapping **mapping);
convert_rc convert_record(convert *frame, const convert_old *record);
convert_rc convert_end_run(convert *frame);
void convert_begin_run(convert *frame, uint32_t corr, bool splittable);

convert_rc convert_second_pass(convert *frame);
convert_rc convert_end_import(convert *frame);
convert_rc convert_verify(convert *frame);

#endif
