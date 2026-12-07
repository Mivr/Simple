#ifndef TOOLS_PARITY_CASES_NOTIFICATIONS_NTCASE_STORY_H
#define TOOLS_PARITY_CASES_NOTIFICATIONS_NTCASE_STORY_H

#include <stddef.h>
#include <stdint.h>

enum { NTCASE_STORY_PUTS = 3 };

typedef struct ntcase_story_put {
    uint8_t offset;
    uint8_t width;
    uint32_t number;
    const char *date;
} ntcase_story_put;

typedef struct ntcase_story_time {
    const char *date;
    int8_t hour;
    int8_t minute;
    int64_t utc;
} ntcase_story_time;

typedef struct ntcase_story_opened {
    uint16_t kind;
    ntcase_story_put puts[NTCASE_STORY_PUTS];
    const char *night;
    int64_t amount_cents;
    ntcase_story_time raised;
    const char *title;
} ntcase_story_opened;

typedef struct ntcase_story_done {
    uint32_t notification;
    uint32_t person;
    ntcase_story_time done;
    const char *note;
    uint16_t announced;
} ntcase_story_done;

extern const ntcase_story_opened ntcase_story_opened_rows[];
extern const size_t ntcase_story_opened_count;
extern const ntcase_story_done ntcase_story_done_rows[];
extern const size_t ntcase_story_done_count;

#endif
