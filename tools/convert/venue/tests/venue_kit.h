#ifndef TOOLS_CONVERT_VENUE_TESTS_VENUE_KIT_H
#define TOOLS_CONVERT_VENUE_TESTS_VENUE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/club_app.h"
#include "lib/rt/rawfile/rawfile.h"
#include "tools/convert/frame/convert.h"
#include "tools/convert/venue/venue_convert.h"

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

extern venue_convert kit_venue;
extern kit_record convert_venue_kit_records[KIT_RECORDS];

void kit_use(const ev_application *application, uint32_t group_bytes, uint32_t window_bytes);
bool convert_venue_kit_reset(void);
const unsigned char *convert_venue_kit_log_bytes(uint64_t *size);
void kit_log_raw(const kit_old *old);
void kit_log(uint16_t type, uint32_t corr, const void *payload, uint32_t bytes);
uint32_t kit_log_called(uint32_t person, int64_t now);
convert_rc kit_convert(convert_report *report);
int kit_read(void);
int kit_find(uint16_t kind, int from);
int kit_count(uint16_t kind);
const void *convert_venue_kit_state(const char *selector);
void kit_identity(uint8_t *identity, uint8_t seed);

#endif
