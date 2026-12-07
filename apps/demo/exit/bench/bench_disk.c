#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/exit/bench/bench.h"

posix_fs_t bench_disk;
posix_clock_t bench_clock;
demo_load_room bench_room;
evhost bench_host;
bench_watch bench_watched;

static posix_fs_sys_t counted_sys;

static const int64_t NS_PER_SECOND = 1000000000;

int64_t bench_now_ns(void) {
    int64_t seconds = 0;
    int64_t nanoseconds = 0;
    (void)posix_clock_sys_libc.gettime(NULL, POSIX_CLOCK_MONOTONIC, &seconds, &nanoseconds);
    return seconds * NS_PER_SECOND + nanoseconds;
}

static int64_t counted_fsync(void *context, int descriptor) {
    int64_t result = posix_fs_libc_fsync(descriptor);
    (void)context;
    bench_watched.fsyncs++;
    bench_watched.synced_ns = bench_now_ns();
    bench_watched.fresh = true;
    return result;
}

bool bench_open_disk(const char *directory) {
    counted_sys = posix_fs_sys_libc;
    counted_sys.fsync = counted_fsync;
    if (!posix_clock_init_real(&bench_clock)) return false;
    return posix_fs_open(&bench_disk, &counted_sys, NULL, directory, BENCH_DIR_MODE) == PORTS_KFS_OK;
}

ports_kfs_t bench_files(void) {
    return posix_fs_port(&bench_disk);
}

bool bench_remove(core_str_t name) {
    ports_kfs_t files = bench_files();
    ports_kfs_err_t result = files.ops->remove(files.ctx, name);
    return result == PORTS_KFS_OK || result == PORTS_KFS_E_NOT_FOUND;
}

uint64_t bench_file_bytes(const char *name) {
    int64_t size = posix_fs_sys_libc.stat_size(NULL, bench_disk.dir_fd, name);
    return size < 0 ? 0 : (uint64_t)size;
}

static bool watch_delivery(void *context, const evhost_delivery *delivery) {
    bench_watch *watch = context;
    if (watch->fresh) {
        watch->first_ns = bench_now_ns() - watch->synced_ns;
        watch->fresh = false;
    }
    watch->delivered++;
    if (delivery->head.kind == EV_KIND_STEP_REFUSED && watch->refold_ns == 0) {
        watch->refold_ns = watch->first_ns;
        watch->refold_bytes = evhost_synced_end(&bench_host);
    }
    return true;
}

evhost_config bench_config(const ev_application *application, uint16_t group_steps) {
    evhost_config config = demo_load_config(&bench_room, application, bench_files(), posix_wall_port(&bench_clock));
    memset(&bench_watched, 0, sizeof bench_watched);
    config.group_steps = group_steps;
    config.outlet = (evhost_outlet){.context = &bench_watched, .deliver = watch_delivery};
    return config;
}
