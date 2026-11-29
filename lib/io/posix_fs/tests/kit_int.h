/* posix_fs/tests/kit_int.h: helpers shared by kit.c (the fake seam) and kit_view.c (inspection). Test-only. */
#ifndef POSIX_FS_TESTS_KIT_INT_H
#define POSIX_FS_TESTS_KIT_INT_H

#include "lib/io/posix_fs/tests/kit.h"

int kf_find_dent(const kf_t *f, const char *name);
int kf_new_ino(kf_t *f, unsigned mode);
void kf_ino_release(kf_t *f, int ino);
int kf_new_dent(kf_t *f, const char *name, int ino);
void kf_drop_dent(kf_t *f, int d);
bool kf_begin(kf_t *f, char letter, int64_t *res); /* counts and logs a seam call; true when it must fail */
void kf_note(kf_t *f, const char *a, const char *b); /* name arguments of the call about to be counted */
uint64_t kf_clip(const kf_t *f, size_t len);
kf_fd_t *kf_fd_get(kf_t *f, int fd);
int64_t kf_pread(void *c, int fd, void *buf, size_t len, uint64_t off);

#endif
