#ifndef APPS_DEMO_EXIT_BENCH_BENCH_H
#define APPS_DEMO_EXIT_BENCH_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/load/demo_load.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_fs/posix_fs.h"

enum { BENCH_SEED = 1, BENCH_DIR_MODE = 0700 };

typedef struct bench_watch {
    uint64_t fsyncs;
    int64_t synced_ns;
    bool fresh;
    int64_t first_ns;
    int64_t refold_ns;
    uint64_t refold_bytes;
    uint64_t delivered;
} bench_watch;

extern posix_fs_t bench_disk;
extern posix_clock_t bench_clock;
extern demo_load_room bench_room;
extern evhost bench_host;
extern bench_watch bench_watched;

int64_t bench_now_ns(void);
bool bench_open_disk(const char *directory);
ports_kfs_t bench_files(void);
bool bench_remove(core_str_t name);
uint64_t bench_file_bytes(const char *name);
evhost_config bench_config(const ev_application *application, uint16_t group_steps);
int bench_sync_probe(const char *directory);
int bench_refold(const char *directory, uint32_t asks);

#endif
