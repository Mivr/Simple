#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_rand/posix_rand.h"
#include "tools/convert/books/books_convert.h"
#include "tools/convert/frame/convert.h"
#include "tools/convert/front/front_convert.h"
#include "tools/convert/money/money_convert.h"
#include "tools/convert/venue/venue_convert.h"

enum {
    CHECK_EXIT_OK = 0,
    CHECK_EXIT_FAILED = 1,
    CHECK_EXIT_USAGE = 2,
    CHECK_MAPPINGS = 4,
    CHECK_PATH_BYTES = 4096,
    CHECK_DIRECTORY_MODE = 0700,
    CHECK_MEMORY_BYTES = 67108864
};

static const char *const result_words[] = {
    "OK",          "ARG",   "WIRING", "CALL_ENTRY", "CLAIMS", "EXISTS", "OLD_MISSING", "OLD_IO",
    "OLD_CORRUPT", "NAMES", "FILE", "CALL", "UNMAPPED", "MAPPING", "KIND", "NO_CALL_KIND",
    "LAYOUT",      "RANGE", "TIME",   "FULL",       "PASS",   "REPLAY", "MOVE"};

static convert frame;
static convert_config config;
static convert_report outcome;
static convert_mapping mappings[CHECK_MAPPINGS];
static venue_convert venue_mapping;
static money_convert money_mapping;
static books_convert books_mapping;
static front_convert front_mapping;
static posix_fs_t old_directory;
static posix_fs_t new_directory;
static char source_path[CHECK_PATH_BYTES];
static char target_path[CHECK_PATH_BYTES];
static _Alignas(16) unsigned char memory[CHECK_MEMORY_BYTES];

static int fail(const char *what, int code) {
    fputs(what, stderr);
    fputc('\n', stderr);
    return code;
}

static bool joined(const char *directory, core_str_t name, char *room) {
    int written = snprintf(room, CHECK_PATH_BYTES, "%s/%.*s", directory, (int)name.len, name.ptr);
    return written > 0 && written < CHECK_PATH_BYTES;
}

static ports_kfs_err_t move_by_rename(void *context, core_str_t source, core_str_t target) {
    const char *directory = context;
    if (!joined(directory, source, source_path) || !joined(directory, target, target_path)) {
        return PORTS_KFS_E_ARG;
    }
    if (rename(source_path, target_path) != 0) {
        return PORTS_KFS_E_IO;
    }
    return PORTS_KFS_OK;
}

static const char *word_of(convert_rc result) {
    size_t index = (size_t)result;
    return index < sizeof result_words / sizeof result_words[0] ? result_words[index] : "UNKNOWN";
}

static void fill_mappings(void) {
    venue_convert_reset(&venue_mapping);
    money_convert_reset(&money_mapping);
    books_convert_reset(&books_mapping);
    front_convert_reset(&front_mapping, FRONT_CONVERT_SYSTEM);
    mappings[0] = venue_convert_mapping(&venue_mapping);
    mappings[1] = money_convert_mapping(&money_mapping);
    mappings[2] = books_convert_mapping(&books_mapping);
    mappings[3] = front_convert_mapping(&front_mapping);
}

static void settle(char **arguments) {
    memset(&config, 0, sizeof config);
    config.application = club_host.application;
    config.old_files = posix_fs_port(&old_directory);
    config.old_name = core_str_from_cstr(arguments[2]);
    config.files = posix_fs_port(&new_directory);
    config.name = core_str_from_cstr(arguments[4]);
    config.mover = (convert_mover){move_by_rename, arguments[3]};
    config.random = prand_port();
    config.mappings = mappings;
    config.mapping_count = CHECK_MAPPINGS;
    config.group_bytes = club_host.group_bytes;
    config.window_bytes = club_host.window_bytes;
    config.tables = club_host.tables;
    config.scratch = club_host.scratch;
    config.scratch_bytes = club_host.scratch_bytes;
    config.memory = memory;
    config.memory_bytes = convert_memory_bytes(&config);
}

static void print_failure(const convert_report *report) {
    printf("file_rc %d\nreplay_rc %d\nold_offset %" PRIu64 "\nold_seq %" PRIu64 "\nold_type 0x%04X\n", (int)report->file,
           (int)report->replay, report->old_offset, report->old_seq, (unsigned)report->old_type);
    printf("system %u\nkind %u\nfield %s\nvalue %" PRIu64 "\nin_tail %d\ntemporary %s\n", (unsigned)report->system,
           (unsigned)report->kind, report->field != NULL ? report->field : "-", report->value, report->in_tail ? 1 : 0,
           report->temporary);
}

static void print_report(const convert_report *report) {
    printf("result %s\n", word_of(report->result));
    printf("old_records %" PRIu64 "\nold_torn_bytes %" PRIu64 "\n", report->old_records, report->old_torn_bytes);
    printf("events %" PRIu64 "\ndeliveries %" PRIu64 "\ngroups %" PRIu64 "\n", report->events, report->deliveries,
           report->groups);
    if (report->result != CONVERT_OK) {
        print_failure(report);
    }
}

static int convert_directories(char **arguments) {
    convert_rc result;
    fill_mappings();
    settle(arguments);
    if (config.memory_bytes == 0 || config.memory_bytes > sizeof memory) {
        return fail("the converter's memory does not fit its buffer", CHECK_EXIT_FAILED);
    }
    memset(&outcome, 0, sizeof outcome);
    result = convert_run(&frame, &config, &outcome);
    print_report(&outcome);
    if (fflush(stdout) != 0) {
        return fail("write failed", CHECK_EXIT_FAILED);
    }
    return result == CONVERT_OK ? CHECK_EXIT_OK : CHECK_EXIT_FAILED;
}

int main(int count, char **arguments) {
    int code;
    if (count != 5) {
        return fail("usage: convert_check <old directory> <old log name> <new directory> <new file name>", CHECK_EXIT_USAGE);
    }
    if (posix_fs_open(&old_directory, &posix_fs_sys_libc, NULL, arguments[1], CHECK_DIRECTORY_MODE) != PORTS_KFS_OK) {
        return fail("cannot open the old directory", CHECK_EXIT_USAGE);
    }
    if (posix_fs_open(&new_directory, &posix_fs_sys_libc, NULL, arguments[3], CHECK_DIRECTORY_MODE) != PORTS_KFS_OK) {
        posix_fs_close(&old_directory);
        return fail("cannot open the new directory", CHECK_EXIT_USAGE);
    }
    code = convert_directories(arguments);
    posix_fs_close(&new_directory);
    posix_fs_close(&old_directory);
    return code;
}
