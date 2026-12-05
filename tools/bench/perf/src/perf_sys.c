#include "tools/bench/perf/perf.h"

static posix_fs_sys_t counting;

static int64_t counted_fsync(void *context, int handle) {
    perf_counts *counts = (perf_counts *)context;
    counts->fsyncs++;
    return posix_fs_sys_libc.fsync(context, handle);
}

static int64_t counted_write(void *context, int handle, const void *bytes, size_t length) {
    perf_counts *counts = (perf_counts *)context;
    int64_t result = posix_fs_sys_libc.write(context, handle, bytes, length);
    counts->writes++;
    counts->written += result > 0 ? (uint64_t)result : 0u;
    return result;
}

const posix_fs_sys_t *perf_sys_counting(void) {
    counting = posix_fs_sys_libc;
    counting.fsync = counted_fsync;
    counting.write = counted_write;
    return &counting;
}

perf_counts perf_sys_read(void *context) {
    if (context == NULL) {
        return (perf_counts){0, 0, 0};
    }
    return *(const perf_counts *)context;
}
