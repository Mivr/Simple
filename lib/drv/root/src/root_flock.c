#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/file.h>
#include <unistd.h>

#include "lib/drv/root/src/root_production.h"

enum { LOCK_FILE_MODE = 0600 };

static ports_lock_err_t flock_acquire(void *context, core_str_t key, uint64_t deadline_ms) {
    root_flock *lock = context;
    int descriptor;
    int failure;
    (void)deadline_ms;
    if (key.ptr == NULL || key.len == 0 || key.len >= sizeof lock->path) return PORTS_LOCK_E_ARG;
    if (lock->descriptor >= 0) return PORTS_LOCK_E_HELD;
    memcpy(lock->path, key.ptr, key.len);
    lock->path[key.len] = '\0';
    descriptor = open(lock->path, O_RDWR | O_CREAT, LOCK_FILE_MODE);
    if (descriptor < 0) return PORTS_LOCK_E_ERROR;
    if (fcntl(descriptor, F_SETFD, FD_CLOEXEC) == 0 && flock(descriptor, LOCK_EX | LOCK_NB) == 0) {
        lock->descriptor = descriptor;
        return PORTS_LOCK_OK;
    }
    failure = errno;
    (void)close(descriptor);
    return failure == EWOULDBLOCK ? PORTS_LOCK_E_BUSY : PORTS_LOCK_E_ERROR;
}

static ports_lock_err_t flock_release(void *context) {
    root_flock *lock = context;
    if (lock->descriptor < 0) return PORTS_LOCK_E_NOT_HELD;
    (void)close(lock->descriptor);
    lock->descriptor = -1;
    return PORTS_LOCK_OK;
}

static bool flock_held(void *context) {
    const root_flock *lock = context;
    return lock->descriptor >= 0;
}

static const ports_lock_ops_t FLOCK_OPS = {.acquire = flock_acquire, .release = flock_release, .held = flock_held};

ports_lock_t root_flock_port(root_flock *lock) {
    memset(lock, 0, sizeof *lock);
    lock->descriptor = -1;
    return (ports_lock_t){.ops = &FLOCK_OPS, .ctx = lock};
}
