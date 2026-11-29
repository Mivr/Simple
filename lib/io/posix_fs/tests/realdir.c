#define _GNU_SOURCE
#include "lib/io/posix_fs/tests/kit.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* ---- real directory helpers --------------------------------------------------------------------------- */

void kit_tmpdir_make(ctest_t *t, char path[KIT_PATH_MAX]) {
    const char *base = getenv("TMPDIR");
    if (base == NULL || base[0] == '\0') {
        base = ".";
    }
    int n = snprintf(path, KIT_PATH_MAX, "%s/posixfs.XXXXXX", base);
    CHECK(t, n > 0 && (size_t)n < KIT_PATH_MAX);
    CHECK(t, mkdtemp(path) != NULL);
}

static bool join(char out[KIT_PATH_MAX], const char *dir, const char *name) {
    int n = snprintf(out, KIT_PATH_MAX, "%s/%s", dir, name);
    return n > 0 && (size_t)n < KIT_PATH_MAX;
}

size_t kit_dir_count(const char *path) {
    DIR *d = opendir(path);
    size_t n = 0;
    if (d == NULL) {
        return SIZE_MAX;
    }
    for (const struct dirent *e = readdir(d); e != NULL; e = readdir(d)) {
        n += (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0) ? 1u : 0u;
    }
    closedir(d);
    return n;
}

size_t kit_tmpdir_remove(ctest_t *t, const char *path) {
    size_t removed = 0;
    DIR *d = opendir(path);
    CHECK(t, d != NULL);
    if (d != NULL) {
        for (const struct dirent *e = readdir(d); e != NULL; e = readdir(d)) {
            static char p[KIT_PATH_MAX];
            if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0 && join(p, path, e->d_name)) {
                CHECK_EQ_I64(t, unlink(p), 0);
                removed++;
            }
        }
        closedir(d);
    }
    CHECK_EQ_I64(t, rmdir(path), 0);
    return removed;
}

bool kit_dir_read(const char *dir, const char *name, unsigned char *out, size_t cap, size_t *len) {
    static char p[KIT_PATH_MAX];
    if (!join(p, dir, name)) {
        return false;
    }
    FILE *fp = fopen(p, "rb");
    if (fp == NULL) {
        return false;
    }
    *len = fread(out, 1, cap, fp);
    bool ok = ferror(fp) == 0 && fgetc(fp) == EOF;
    fclose(fp);
    return ok;
}

bool kit_dir_put(const char *dir, const char *name, const void *data, size_t len) {
    static char p[KIT_PATH_MAX];
    FILE *fp = join(p, dir, name) ? fopen(p, "wb") : NULL;
    if (fp == NULL) {
        return false;
    }
    bool ok = len == 0u || fwrite(data, 1, len, fp) == len;
    return fclose(fp) == 0 && ok;
}

size_t kit_fd_count(void) {
    DIR *d = opendir("/proc/self/fd");
    size_t n = 0;
    if (d == NULL) {
        return SIZE_MAX;
    }
    for (const struct dirent *e = readdir(d); e != NULL; e = readdir(d)) {
        n += (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0) ? 1u : 0u;
    }
    closedir(d);
    return n;
}
