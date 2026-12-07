/* The real libc seam: blocking getrandom(2), flags 0. */
#define _GNU_SOURCE
#include <errno.h>
#include <sys/random.h>

#include "lib/io/posix_rand/posix_rand.h"

static int64_t sys_get(void *ctx, uint8_t *buf, size_t len) {
    (void)ctx;
    ssize_t r = getrandom(buf, len, 0);
    if (r < 0) {
        return -(int64_t)errno;
    }
    return (int64_t)r;
}

const prand_sys_t prand_sys_libc = {sys_get};
