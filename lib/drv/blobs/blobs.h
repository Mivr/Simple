#ifndef LIB_DRV_BLOBS_BLOBS_H
#define LIB_DRV_BLOBS_BLOBS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"
#include "lib/mod/io/catalog/io_catalog.h"

enum {
    BLOBS_BYTES_MAX = 1048576,
    BLOBS_STREAMS = 8,
    BLOBS_PARTS_MAX = 1024,
    BLOBS_KINDS = 16,
    BLOBS_WINDOWS = 2,
    BLOBS_ANSWERS = 16,
    BLOBS_LISTING = 16,
    BLOBS_CHUNK_BYTES = 4096,
    BLOBS_FILE_MODE = 0600
};

enum { BLOBS_STREAM_IDLE_MS = 120000 };

typedef struct blobs_kinds {
    uint16_t system;
    uint16_t part_kind;
    uint16_t close_kind;
    uint16_t stored_kind;
    bool stored_only;
    uint8_t reserved;
} blobs_kinds;

typedef struct blobs_windows {
    uint32_t next;
    uint32_t reserved;
    _Alignas(16) unsigned char content[BLOBS_WINDOWS][BLOBS_BYTES_MAX];
} blobs_windows;

typedef struct blobs_config {
    evhost *host;
    ports_kfs_t files;
    const blobs_kinds *kinds;
    blobs_windows *windows;
    uint64_t keep_free_bytes;
    uint16_t kind_count;
    uint16_t reserved[3];
} blobs_config;

typedef struct blobs_stream {
    uint64_t stream;
    uint64_t received;
    uint32_t parts;
    uint32_t idle_ms;
    uint16_t system;
    uint8_t row;
    uint8_t state;
    uint32_t reserved;
} blobs_stream;

typedef struct blobs_pending {
    io_blob_stored record;
    uint16_t system;
    uint16_t kind;
    uint32_t reserved;
} blobs_pending;

typedef struct blobs {
    blobs_config config;
    blobs_kinds kinds[BLOBS_KINDS];
    blobs_stream streams[BLOBS_STREAMS];
    blobs_pending pending[BLOBS_ANSWERS];
    drv_inlet inlet;
    _Alignas(8) unsigned char held[IO_BLOB_STORED_BYTES];
    uint32_t pending_first;
    uint32_t pending_count;
    bool ready;
    bool low_space;
    uint8_t reserved[6];
    ports_kfs_dirent_t listing[BLOBS_LISTING];
    unsigned char chunk[BLOBS_CHUNK_BYTES];
    _Alignas(16) unsigned char work[BLOBS_BYTES_MAX];
} blobs;

typedef struct blobs_put_request {
    uint16_t system;
    uint16_t kind;
    uint8_t source;
    uint8_t reserved[3];
    uint64_t stream;
    const unsigned char *bytes;
    uint64_t len;
} blobs_put_request;

bool blobs_init(blobs *store, const blobs_config *config);
drv blobs_driver(blobs *store);
bool blobs_put(blobs *store, const blobs_put_request *put, unsigned char *hash);
const unsigned char *blobs_window(void *context, const unsigned char *hash, uint32_t *bytes);

#endif
