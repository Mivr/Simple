#ifndef LIB_RT_RAWFILE_RAWFILE_H
#define LIB_RT_RAWFILE_RAWFILE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evcontract/evcontract.h"

enum {
    RAWFILE_VERSION = 1,
    RAWFILE_HEADER_BYTES = 64,
    RAWFILE_FRAME_BYTES = 16,
    RAWFILE_ORIGIN_BYTES = 16,
    RAWFILE_COMMIT_BYTES = 40,
    RAWFILE_EVENT_HEAD_AT = RAWFILE_FRAME_BYTES,
    RAWFILE_RECEIVED_HEAD_AT = RAWFILE_FRAME_BYTES + RAWFILE_ORIGIN_BYTES,
    RAWFILE_REFERENCE_BYTES = RAWFILE_RECEIVED_HEAD_AT + EV_HEAD_BYTES + 8,
    RAWFILE_ORIGIN_WINDOW_BYTES = RAWFILE_EVENT_HEAD_AT + EV_MAX_EVENT_BYTES,
    RAWFILE_MAX_RECORD_BYTES = RAWFILE_RECEIVED_HEAD_AT + EV_MAX_EVENT_BYTES,
    RAWFILE_MAX_BODY_BYTES = 32768,
    RAWFILE_MIN_GROUP_BYTES = RAWFILE_MAX_RECORD_BYTES,
    RAWFILE_MAX_GROUP_BYTES = 67108864,
    RAWFILE_MIN_WINDOW_BYTES = RAWFILE_MAX_RECORD_BYTES,
    RAWFILE_MAX_NAME_BYTES = 55,
    RAWFILE_FILE_MODE = 0600
};

typedef enum rawfile_type {
    RAWFILE_EVENT = 1,
    RAWFILE_RECEIVED = 2,
    RAWFILE_OPEN = 3,
    RAWFILE_COMMIT = 4,
    RAWFILE_IMPORT = 5
} rawfile_type;

typedef enum rawfile_rc {
    RAWFILE_OK = 0,
    RAWFILE_END,
    RAWFILE_ARG,
    RAWFILE_MISSING,
    RAWFILE_IO,
    RAWFILE_NO_SPACE,
    RAWFILE_CORRUPT,
    RAWFILE_REFUSED,
    RAWFILE_CLOSED,
    RAWFILE_POISONED,
    RAWFILE_DAMAGED,
    RAWFILE_UNSAVED
} rawfile_rc;

typedef struct rawfile_origin {
    uint16_t system;
    uint64_t seq;
    uint64_t offset;
    uint32_t crc;
} rawfile_origin;

typedef struct rawfile_record {
    rawfile_type type;
    uint16_t system;
    uint32_t size;
    uint32_t crc;
    uint64_t offset;
    uint64_t group;
    rawfile_origin origin;
    ev_head head;
    const unsigned char *payload;
    const unsigned char *body;
    uint32_t body_bytes;
    const unsigned char *bytes;
} rawfile_record;

typedef struct rawfile_event {
    uint16_t system;
    const rawfile_origin *origin;
    ev_head head;
} rawfile_event;

typedef bool (*rawfile_visit_fn)(void *context, const rawfile_record *record);

typedef struct rawfile_guard {
    bool poisoned;
} rawfile_guard;

typedef struct rawfile_open_args {
    ports_kfs_t files;
    ports_random_t random;
    core_str_t name;
    rawfile_guard *guard;
    uint32_t group_max;
    bool read_only;
    bool import;
    unsigned char *buffer;
    uint32_t buffer_bytes;
    rawfile_visit_fn visit;
    void *context;
} rawfile_open_args;

typedef struct rawfile_opened {
    uint64_t records;
    uint64_t groups;
    uint64_t end;
    uint64_t torn_bytes;
    bool created;
    bool poisoned;
    bool saved;
    uint64_t saved_at;
} rawfile_opened;
enum {
    RAWFILE_CUT_HEAD_BYTES = 48,
    RAWFILE_CUT_LIMIT_GROUPS = 64,
    RAWFILE_FIRST_GROUP_MAX = RAWFILE_FRAME_BYTES + RAWFILE_MAX_BODY_BYTES + RAWFILE_COMMIT_BYTES
};

typedef struct rawfile {
    ports_kfs_t files;
    core_str_t name;
    rawfile_guard *guard;
    uint64_t value;
    uint64_t synced_end;
    uint64_t next_group;
    uint32_t group_max;
    bool read_only;
    bool open;
} rawfile;

typedef struct rawfile_cursor {
    unsigned char *window;
    uint32_t window_cap;
    uint32_t window_bytes;
    uint64_t window_at;
    uint64_t offset;
} rawfile_cursor;

rawfile_rc rawfile_open(rawfile *file, const rawfile_open_args *args, rawfile_opened *opened);
rawfile_rc rawfile_commit(rawfile *file, unsigned char *group, uint32_t used, uint32_t cap);
void rawfile_close(rawfile *file);
bool rawfile_is_open(const rawfile *file);
uint64_t rawfile_synced_end(const rawfile *file);
uint32_t rawfile_group_max(const rawfile *file);
rawfile_rc rawfile_unpoison(ports_kfs_t files, core_str_t name);

bool rawfile_cursor_init(rawfile_cursor *cursor, unsigned char *window, uint32_t window_cap, uint64_t offset);
rawfile_rc rawfile_next(const rawfile *file, rawfile_cursor *cursor, rawfile_record *record);

uint32_t rawfile_event_bytes(rawfile_type type, uint32_t len);
uint32_t rawfile_put_event(unsigned char *place, uint32_t cap, const rawfile_event *event);
uint32_t rawfile_put_body(unsigned char *place, uint32_t cap, rawfile_type type, ev_bytes body);
bool rawfile_seal(unsigned char *record, uint32_t cap);
bool rawfile_parse(const unsigned char *bytes, uint32_t available, uint64_t offset, rawfile_record *record);
uint32_t rawfile_crc32c(const void *bytes, size_t count);
rawfile_rc rawfile_resolve(const rawfile *file, rawfile_record *record, unsigned char *window, uint32_t window_cap);

#endif
