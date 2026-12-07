#ifndef TOOLS_CONVERT_BOOKS_TESTS_BOOKS_KIT_H
#define TOOLS_CONVERT_BOOKS_TESTS_BOOKS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/rawfile/rawfile.h"
#include "tools/convert/frame/convert.h"
#include "tools/convert/books/books_convert.h"
#include "tools/convert/books/tests/books_oldlog.h"

enum { KIT_RECORDS = 512, KIT_COPY_BYTES = 1600, KIT_BOOKS = BOOKS_CONVERT_SYSTEM };

enum { KIT_FUZZ_GROUP_BYTES = 262144, KIT_FUZZ_EVENTS = 160, KIT_FUZZ_EVENT_BYTES = 1024 };

typedef struct kit_record {
    rawfile_type type;
    uint16_t system;
    uint64_t group;
    ev_head head;
    uint32_t bytes;
    unsigned char copy[KIT_COPY_BYTES];
} kit_record;



extern books_convert kit_books;
extern kit_record kit_records[KIT_RECORDS];

void kit_use(const ev_application *application);
void kit_use_group(uint32_t group_bytes);
uint32_t kit_group(void);
uint64_t kit_fuzz_need(void);
bool kit_fuzz_fits(const convert_report *report, int count);
bool kit_reset(void);
convert_rc kit_convert(convert_report *report);
int kit_read(void);
int kit_find(uint16_t kind, int from);
int kit_count(uint16_t kind);
const void *kit_state(const char *selector);
convert_rc kit_direct_convert(convert_report *report);
int kit_direct_read(void);
const unsigned char *kit_payload(uint16_t kind, int nth);
int kit_one(uint16_t type, const void *payload, uint32_t bytes, uint16_t kind);

#endif
