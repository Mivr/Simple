#ifndef APPS_DEMO_EXIT_TESTS_EXIT_CONVERT_H
#define APPS_DEMO_EXIT_TESTS_EXIT_CONVERT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/exit.h"

typedef struct exit_conv_record {
    uint16_t system;
    uint16_t kind;
    uint64_t cause;
    int64_t time_us;
    const rawfile_origin *origin;
    const void *payload;
    uint32_t len;
} exit_conv_record;

typedef struct exit_conv_placed {
    uint16_t system;
    uint64_t seq;
    uint64_t offset;
} exit_conv_placed;

rawfile_rc exit_conv_create(void);
bool exit_conv_put(const exit_conv_record *record, exit_conv_placed *placed);
rawfile_rc exit_conv_commit(void);
rawfile_rc exit_conv_end_import(void);
void exit_conv_close(void);
uint64_t exit_conv_end(void);
uint64_t exit_conv_records(void);

#endif
