#ifndef TOOLS_CONVERT_MONEY_TESTS_MONEY_KIT_H
#define TOOLS_CONVERT_MONEY_TESTS_MONEY_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/rawfile/rawfile.h"
#include "tools/convert/frame/convert.h"
#include "tools/convert/money/money_convert.h"
#include "tools/convert/money/tests/money_oldlog.h"

enum { KIT_RECORDS = 512, KIT_COPY_BYTES = 1600, KIT_MONEY = MONEY_CONVERT_SYSTEM };

enum { KIT_FUZZ_GROUP_BYTES = 262144, KIT_FUZZ_EVENTS = 160, KIT_FUZZ_EVENT_BYTES = 1024 };

typedef struct kit_record {
    rawfile_type type;
    uint16_t system;
    uint64_t group;
    ev_head head;
    uint32_t bytes;
    unsigned char copy[KIT_COPY_BYTES];
} kit_record;



extern money_convert convert_money_kit_money;
extern kit_record convert_money_kit_records[KIT_RECORDS];

void convert_money_kit_use(const ev_application *application);
void convert_money_kit_use_group(uint32_t group_bytes);
uint32_t convert_money_kit_group(void);
uint64_t convert_money_kit_fuzz_need(void);
bool convert_money_kit_fuzz_fits(const convert_report *report, int count);
bool convert_money_kit_reset(void);
convert_rc convert_money_kit_convert(convert_report *report);
int convert_money_kit_read(void);
int convert_money_kit_find(uint16_t kind, int from);
int convert_money_kit_count(uint16_t kind);
const void *convert_money_kit_state(const char *selector);
convert_rc convert_money_kit_direct_convert(convert_report *report);
int convert_money_kit_direct_read(void);
const unsigned char *convert_money_kit_payload(uint16_t kind, int nth);
int kit_one(uint16_t type, const void *payload, uint32_t bytes, uint16_t kind);

#endif
