#ifndef TOOLS_CONVERT_MONEY_TESTS_MONEY_KIT_H
#define TOOLS_CONVERT_MONEY_TESTS_MONEY_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/rawfile/rawfile.h"
#include "tools/convert/frame/convert.h"
#include "tools/convert/money/money_convert.h"

enum { KIT_RECORDS = 512, KIT_COPY_BYTES = 1600, KIT_VERSION = 1, KIT_MONEY = MONEY_CONVERT_SYSTEM };

typedef struct {
    rawfile_type type;
    uint16_t system;
    uint64_t group;
    ev_head head;
    uint32_t bytes;
    unsigned char copy[KIT_COPY_BYTES];
} kit_record;

typedef struct {
    uint16_t type;
    uint8_t version;
    uint32_t corr;
    const void *payload;
    uint32_t bytes;
} kit_old;

typedef struct {
    uint16_t type;
    uint32_t corr;
    uint32_t owner;
    uint8_t field;
    const char *text;
    uint32_t parts;
} kit_text;

extern money_convert kit_money;
extern kit_record kit_records[KIT_RECORDS];

void kit_use(const ev_application *application);
bool kit_reset(void);
const unsigned char *kit_log_bytes(uint64_t *size);
void kit_log_raw(const kit_old *old);
void kit_log(uint16_t type, uint32_t corr, const void *payload, uint32_t bytes);
uint32_t kit_log_called(uint32_t person, int64_t now);
convert_rc kit_convert(convert_report *report);
int kit_read(void);
int kit_find(uint16_t kind, int from);
int kit_count(uint16_t kind);
const void *kit_state(const char *selector);
convert_rc kit_direct_convert(convert_report *report);
int kit_direct_read(void);
const unsigned char *kit_payload(uint16_t kind, int nth);
int kit_one(uint16_t type, const void *payload, uint32_t bytes, uint16_t kind);
uint32_t kit_log_text(const kit_text *text);

#endif
