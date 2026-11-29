/* The real libc seam: clock_gettime on the named clock. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <time.h>

#include "lib/io/posix_clock/posix_clock.h"

static int64_t sys_gettime(void *ctx, int clock_id, int64_t *sec, int64_t *nsec) {
    (void)ctx;
    clockid_t id;
    if (clock_id == POSIX_CLOCK_MONOTONIC) {
        id = CLOCK_MONOTONIC;
    } else if (clock_id == POSIX_CLOCK_REALTIME) {
        id = CLOCK_REALTIME;
    } else {
        return -EINVAL;
    }
    struct timespec ts;
    if (clock_gettime(id, &ts) != 0) {
        return -(int64_t)errno;
    }
    *sec = (int64_t)ts.tv_sec;
    *nsec = (int64_t)ts.tv_nsec;
    return 0;
}

const posix_clock_sys_t posix_clock_sys_libc = {sys_gettime};
