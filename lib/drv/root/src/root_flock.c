#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/file.h>

#include "lib/drv/root/src/root_production.h"
#include "lib/io/posix_fs/posix_fs.h"

static const char WORKING_DIRECTORY[] = ".";
static const char TOP_DIRECTORY[] = "/";

static int64_t open_in(const char *dir, const char *name) {
    const posix_fs_sys_t *sys = &posix_fs_sys_libc;
    int64_t directory = sys->open_dir(NULL, dir);
    int64_t descriptor;
    int32_t folder;
    if (directory < 0 || directory > INT32_MAX) return -1;
    folder = directory & INT32_MAX;
    descriptor = sys->openat(NULL, folder, name, POSIX_FS_OPEN_APPEND_NEW);
    if (descriptor == -EEXIST) descriptor = sys->openat(NULL, folder, name, POSIX_FS_OPEN_APPEND);
    (void)sys->close(NULL, folder);
    return descriptor;
}

static int64_t open_lock_file(root_flock *lock) {
    size_t cut = strlen(lock->path);
    while (cut > 0 && lock->path[cut - 1u] != '/') cut--;
    if (cut == 0) return open_in(WORKING_DIRECTORY, lock->path);
    if (cut == 1) return open_in(TOP_DIRECTORY, lock->path + 1);
    lock->path[cut - 1u] = '\0';
    return open_in(lock->path, lock->path + cut);
}

static ports_lock_err_t lock_opened(root_flock *lock, int32_t descriptor) {
    int failure;
    if (flock(descriptor, LOCK_EX | LOCK_NB) == 0) {
        lock->descriptor = descriptor;
        return PORTS_LOCK_OK;
    }
    failure = errno;
    (void)posix_fs_sys_libc.close(NULL, descriptor);
    return failure == EWOULDBLOCK ? PORTS_LOCK_E_BUSY : PORTS_LOCK_E_ERROR;
}

static ports_lock_err_t flock_acquire(void *context, core_str_t key, uint64_t deadline_ms) {
    root_flock *lock = context;
    int64_t descriptor;
    (void)deadline_ms;
    if (key.ptr == NULL || key.len == 0 || key.len >= sizeof lock->path) return PORTS_LOCK_E_ARG;
    if (lock->descriptor >= 0) return PORTS_LOCK_E_HELD;
    memcpy(lock->path, key.ptr, key.len);
    lock->path[key.len] = '\0';
    descriptor = open_lock_file(lock);
    if (descriptor < 0 || descriptor > INT32_MAX) return PORTS_LOCK_E_ERROR;
    return lock_opened(lock, descriptor & INT32_MAX);
}

static ports_lock_err_t flock_release(void *context) {
    root_flock *lock = context;
    if (lock->descriptor < 0) return PORTS_LOCK_E_NOT_HELD;
    (void)posix_fs_sys_libc.close(NULL, lock->descriptor);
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
