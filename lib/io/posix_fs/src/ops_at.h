/* posix_fs/src/ops_at.h: the read_at and truncate entries of the kfs table (internal; see posix_fs.h). */
#ifndef POSIX_FS_SRC_OPS_AT_H
#define POSIX_FS_SRC_OPS_AT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/io/posix_fs/posix_fs.h"

/* The real pread entry of posix_fs_sys_libc. */
int64_t posix_fs_sys_pread(void *ctx, int fd, void *buf, size_t len, uint64_t offset);
/* Shared helpers of posix_fs.c: errno mapping, check 3 and 4 with the NUL-terminated name copy, EINTR-repeating
 * seam calls, and the close whose result is ignored. */
ports_kfs_err_t posix_fs_map(int64_t r);
ports_kfs_err_t posix_fs_gate_name(const posix_fs_t *f, core_str_t name, char *nm);
int64_t posix_fs_c_openat(const posix_fs_t *f, const char *nm, posix_fs_open_kind_t kind);
int64_t posix_fs_c_fsize(const posix_fs_t *f, int fd);
int64_t posix_fs_c_fsync(const posix_fs_t *f, int fd);
void posix_fs_c_close(const posix_fs_t *f, int fd);
int64_t posix_fs_c_unlinkat(const posix_fs_t *f, const char *nm);
/* Write p[*done..n) with the short-write loop; *done counts the bytes accepted (defined in replace.c). */
ports_kfs_err_t posix_fs_write_all(const posix_fs_t *f, int fd, const unsigned char *p, size_t n, size_t *done);
ports_kfs_err_t posix_fs_op_replace(void *c, core_str_t name, const void *p, size_t n, uint16_t mode);

ports_kfs_err_t posix_fs_op_read_at(void *ctx, core_str_t name, uint64_t offset, void *buf, size_t cap, size_t *n);
ports_kfs_err_t posix_fs_op_truncate(void *ctx, core_str_t name, uint64_t size);

#endif
