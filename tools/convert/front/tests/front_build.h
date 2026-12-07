#ifndef TOOLS_CONVERT_FRONT_TESTS_FRONT_BUILD_H
#define TOOLS_CONVERT_FRONT_TESTS_FRONT_BUILD_H

#include <stdint.h>

#include "tools/convert/front/old/old_notify.h"

enum { BUILD_NOW = 1767200000, BUILD_PERSON = 5, BUILD_LABOUR_KIND = 0x0601, BUILD_MONEY_KIND = 0x1004 };

typedef struct build_opened {
    uint16_t kind;
    uint8_t seed;
    int32_t night;
    int64_t raised;
    int64_t amount;
    const char *title;
} build_opened;

void build_subject(uint16_t kind, uint8_t seed, uint8_t *subject);
build_opened build_opened_of(uint16_t kind, uint8_t seed);
void build_log_opened(uint32_t corr, const build_opened *spec);
void build_log_done(uint32_t corr, uint32_t notification, uint16_t note_len, int64_t when);
void build_log_part(uint32_t corr, uint32_t notification, const char *note, uint8_t part);
void build_log_note(uint32_t corr, uint32_t notification, const char *note);
void build_log_rejected(uint32_t corr, uint32_t notification, uint16_t command, uint8_t reason);

#endif
