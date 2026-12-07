#ifndef TOOLS_CONVERT_FRAME_TESTS_FIXTURE_KIT_H
#define TOOLS_CONVERT_FRAME_TESTS_FIXTURE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/convert/frame/convert.h"
#include "tools/convert/frame/tests/fixture_app.h"
#include "tools/convert/frame/tests/fixture_map.h"

enum {
    KIT_GROUP_BYTES = RAWFILE_MIN_GROUP_BYTES,
    KIT_WINDOW_BYTES = RAWFILE_MIN_WINDOW_BYTES,
    KIT_RECORDS = 256,
    KIT_COPY_BYTES = 160,
    KIT_LOG_MAX = 262144,
    KIT_FILE_MAX = 1048576
};

typedef struct kit_record {
    rawfile_type type;
    uint16_t system;
    uint64_t offset;
    uint64_t group;
    rawfile_origin origin;
    ev_head head;
    uint32_t bytes;
    unsigned char copy[KIT_COPY_BYTES];
} kit_record;

typedef struct kit_old {
    uint16_t type;
    uint8_t version;
    uint32_t corr;
    fixture_old_note note;
} kit_old;

extern convert kit_frame;
extern fixture_map_state kit_map;
extern kit_record convert_frame_kit_records[KIT_RECORDS];
extern simfs_t kit_old_fs;
extern simfs_t kit_new_fs;

bool convert_frame_kit_reset(void);
core_str_t kit_name(const char *text);
core_str_t kit_old_name(void);
core_str_t kit_out_name(void);

void kit_log_start(uint64_t first_seq);
uint64_t convert_frame_kit_log_called(uint32_t person, int64_t now);
void convert_frame_kit_log_raw(const unsigned char *payload, uint16_t type, uint8_t version, uint32_t corr);
void kit_log_old(const kit_old *old);
void kit_log_note(uint16_t type, uint32_t corr, int32_t amount, int64_t when);
unsigned char *kit_log_image(void);
uint64_t kit_log_size(void);
void kit_log_resize(uint64_t size);
bool kit_log_store(void);

convert_config convert_frame_kit_config(void);
convert_rc convert_frame_kit_convert(convert_report *report);
convert_rc kit_convert_with(const convert_config *config, convert_report *report);

int convert_frame_kit_read(core_str_t name);
int convert_frame_kit_find(rawfile_type type, uint16_t system, uint16_t kind, int from);
bool kit_file(simfs_t *store, core_str_t name, unsigned char *into, uint64_t *size);
bool kit_exists(simfs_t *store, core_str_t name);
evhost_rc kit_host_open(core_str_t name);
evreplay_rc kit_replay(core_str_t name, bool fold_only, evreplay_report *report);
ports_kfs_err_t kit_move(void *context, core_str_t source, core_str_t target);

#endif
