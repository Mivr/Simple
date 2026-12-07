#ifndef TOOLS_CONVERT_FRONT_TESTS_FRONT_KIT_H
#define TOOLS_CONVERT_FRONT_TESTS_FRONT_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/club_app.h"
#include "lib/rt/rawfile/rawfile.h"
#include "tools/convert/frame/convert.h"
#include "tools/convert/front/front_convert.h"

enum { KIT_RECORDS = 256, KIT_COPY_BYTES = 1600, KIT_VERSION = 1 };

typedef struct kit_record {
    rawfile_type type;
    uint16_t system;
    uint64_t group;
    ev_head head;
    uint32_t bytes;
    unsigned char copy[KIT_COPY_BYTES];
} kit_record;

typedef struct kit_old {
    uint16_t type;
    uint8_t version;
    uint32_t corr;
    const void *payload;
    uint32_t bytes;
} kit_old;

typedef struct kit_choice {
    const ev_application *application;
    uint32_t group_bytes;
    uint32_t window_bytes;
    uint16_t system;
} kit_choice;

extern front_convert convert_front_kit_front;
extern kit_record convert_front_kit_records[KIT_RECORDS];

void convert_front_kit_use(const kit_choice *choice);
bool convert_front_kit_reset(void);
const unsigned char *convert_front_kit_log_bytes(uint64_t *size);
void convert_front_kit_log_raw(const kit_old *old);
void convert_front_kit_log(uint16_t type, uint32_t corr, const void *payload, uint32_t bytes);
uint32_t convert_front_kit_log_called(uint32_t person, int64_t now);
convert_rc convert_front_kit_convert(convert_report *report);
int convert_front_kit_read(void);
int convert_front_kit_find(rawfile_type type, uint16_t system, uint16_t kind, int from);
int convert_front_kit_count(rawfile_type type, uint16_t system, uint16_t kind);
const void *convert_front_kit_state(uint16_t system, const char *selector);
void convert_front_kit_identity(uint8_t *identity, uint8_t seed);

#endif
