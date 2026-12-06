#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "tools/lake/print/tests/lakekit.h"

enum { LAKEGEN_PATH_BYTES = 4096, LAKEGEN_MOST_GROUPS = 100000, LAKEGEN_DIRECTORY_MODE = 0700 };

static const int64_t lakegen_day_us = 86400000000;
static const int64_t lakegen_first_day_us = 1767225600000000;

static char lakegen_directory[LAKEGEN_PATH_BYTES];
static posix_fs_t lakegen_files;

static bool read_groups(const char *text, uint64_t *groups) {
    uint64_t value = 0;
    size_t index;
    for (index = 0; text[index] >= '0' && text[index] <= '9' && value <= LAKEGEN_MOST_GROUPS; index++) {
        value = value * 10u + (uint64_t)(text[index] - '0');
    }
    *groups = value;
    return index > 0 && text[index] == '\0' && value <= LAKEGEN_MOST_GROUPS;
}

static bool open_file(const char *path) {
    const char *slash = strrchr(path, '/');
    size_t directory_bytes = slash == NULL ? 0 : (size_t)(slash - path);
    if (slash == NULL || directory_bytes == 0 || directory_bytes >= sizeof lakegen_directory) return false;
    memcpy(lakegen_directory, path, directory_bytes);
    lakegen_directory[directory_bytes] = '\0';
    if (posix_fs_open(&lakegen_files, &posix_fs_sys_libc, NULL, lakegen_directory, LAKEGEN_DIRECTORY_MODE) != PORTS_KFS_OK) {
        return false;
    }
    return lakekit_open(posix_fs_port(&lakegen_files), core_str_from_cstr(slash + 1), 1);
}

static bool stage_events(uint64_t group) {
    lakekit_spec first = {1, 4097, 2 * group - 1, lakegen_first_day_us + (int64_t)((group * 3u) % 4u) * lakegen_day_us, 0};
    lakekit_spec second = {1, 4098, 2 * group, INT64_MIN, (uint32_t)((group * 13u) % 40u)};
    lakekit_spec third = {3, 12289, group / 5u, -(int64_t)group * 1000000, 64};
    first.time_us += (int64_t)group;
    first.len = (uint32_t)(group % 5u) * 3u;
    if (group % 4u != 0) second.time_us = lakegen_first_day_us - lakegen_day_us + (int64_t)group;
    if (!lakekit_event(&first) || !lakekit_event(&second)) return false;
    return group % 5u != 0 || lakekit_event(&third);
}

static bool add_group(uint64_t group) {
    lakekit_spec received = {2, 8193, group - 1, 0, 0};
    uint64_t previous = lakekit_last_group();
    if (!stage_events(group)) return false;
    if (group > 1 && !lakekit_received(&received, previous)) return false;
    return lakekit_commit();
}

int main(int count, char **arguments) {
    uint64_t groups = 0;
    uint64_t group;
    bool written = true;
    if (count != 3 || !read_groups(arguments[2], &groups)) {
        (void)fputs("usage: lakegen <directory>/<raw file> <groups>\n", stderr);
        return 1;
    }
    if (!open_file(arguments[1])) {
        (void)fputs("lakegen: cannot open the raw file\n", stderr);
        return 1;
    }
    for (group = lakekit_groups() + 1; group <= groups && written; group++) written = add_group(group);
    posix_fs_close(&lakegen_files);
    if (!written) (void)fputs("lakegen: cannot write a group\n", stderr);
    return written ? 0 : 1;
}
