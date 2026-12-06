#include <stdio.h>
#include <string.h>

#include "lib/sim/simfs/simfs.h"
#include "tools/bench/perf/perf.h"
#include "tools/bench/perf/perf_program.h"

static perf_plan_room plan_room;
static perf_drive_room drive_room;
static case_file case_room;
static char case_text_room[CASE_BYTES];
static char event_room[PERF_EVENT_FILE_BYTES];
static _Alignas(16) unsigned char sim_store[PERF_SIM_STORE_BYTES];
static simfs_t simulated;
static posix_fs_t directory;
static perf_counts real_counts;
static unsigned char digest_room[PERF_DIGEST_BYTES];

static const char usage_text[] =
    "usage: perf_bench entries\n"
    "       perf_bench digest crc|words <rounds, at most 6 digits>\n"
    "       perf_bench drive <case file> <directory> [<calls together, 1 to 4> [<group MiB, 4 to 16>]]\n"
    "       perf_bench sim <case file> <event file or -> [<calls together, 1 to 4> [<group MiB, 4 to 16>]]\n";

static perf_exit say(core_buf_t *out, const char *lead, const char *detail, perf_exit code) {
    core_buf_put_str(out, core_str_from_cstr(lead));
    core_buf_put_str(out, core_str_from_cstr(detail));
    core_buf_put_char(out, '\n');
    return code;
}

static bool file_read(const char *path, char *room, size_t capacity, size_t *length) {
    FILE *stream = fopen(path, "rb");
    bool whole;
    bool failed;
    if (stream == NULL) {
        return false;
    }
    *length = fread(room, 1, capacity, stream);
    whole = *length < capacity || fgetc(stream) == EOF;
    failed = ferror(stream) != 0;
    return fclose(stream) == 0 && whole && !failed;
}

static bool read_case(const char *path, core_buf_t *out) {
    size_t length = 0;
    if (!file_read(path, case_text_room, sizeof case_text_room, &length)) {
        return false;
    }
    return case_read(&case_room, (core_str_t){case_text_room, length}, out) == CASE_OK;
}

static perf_counts simulated_read(void *context) {
    return (perf_counts){simfs_fsyncs((const simfs_t *)context), 0, 0};
}

static perf_exit drive(ports_kfs_t files, perf_probe probe, core_buf_t *out) {
    perf_rc result;
    drive_room.probe = probe;
    result = perf_drive_run(&drive_room, files, &case_room);
    perf_drive_print(&drive_room.report, out);
    if (result != PERF_OK) {
        return say(out, "the drive stopped: ", perf_rc_text(result), PERF_EXIT_FAIL);
    }
    return PERF_EXIT_OK;
}

static perf_exit drive_real(char **arguments, core_buf_t *out) {
    perf_exit code;
    if (!read_case(arguments[2], out)) {
        return say(out, "cannot read the case ", arguments[2], PERF_EXIT_USAGE);
    }
    real_counts = (perf_counts){0, 0, 0};
    if (posix_fs_open(&directory, perf_sys_counting(), &real_counts, arguments[3], PERF_DIRECTORY_MODE) != PORTS_KFS_OK) {
        return say(out, "cannot open the directory ", arguments[3], PERF_EXIT_USAGE);
    }
    code = drive(posix_fs_port(&directory), (perf_probe){&real_counts, perf_sys_read}, out);
    posix_fs_close(&directory);
    return code;
}

static bool load_simulated(const char *path) {
    bool empty = strcmp(path, "-") == 0;
    size_t length = 0;
    uint64_t disk;
    size_t need;
    ports_kfs_t files;
    if (!empty && !file_read(path, event_room, sizeof event_room, &length)) {
        return false;
    }
    disk = perf_sim_disk_bytes(drive_room.root, length);
    need = simfs_storage_bytes(PERF_SIM_FILES, (size_t)disk);
    if (disk == 0 || need == 0 || need > sizeof sim_store || !simfs_init(&simulated, sim_store, need, PERF_SIM_FILES, (size_t)disk)) {
        return false;
    }
    files = simfs_port(&simulated);
    return empty || files.ops->append_sync(files.ctx, parity_new_file_name(), event_room, length) == PORTS_KFS_OK;
}

static perf_exit drive_simulated(char **arguments, core_buf_t *out) {
    perf_exit code;
    if (!read_case(arguments[2], out)) {
        return say(out, "cannot read the case ", arguments[2], PERF_EXIT_USAGE);
    }
    if (!load_simulated(arguments[3])) {
        return say(out, "cannot load the event file ", arguments[3], PERF_EXIT_USAGE);
    }
    code = drive(simfs_port(&simulated), (perf_probe){&simulated, simulated_read}, out);
    if (code == PERF_EXIT_OK && !perf_sim_room_kept(simfs_port(&simulated), drive_room.root)) {
        return say(out, "the run wrote past its room on the simulated disk", "", PERF_EXIT_FAIL);
    }
    return code;
}

static bool number_of(const char *text, size_t most_digits, uint32_t *value) {
    size_t length = strlen(text);
    *value = 0;
    if (length == 0 || length > most_digits) {
        return false;
    }
    for (size_t index = 0; index < length; index++) {
        if (text[index] < '0' || text[index] > '9') {
            return false;
        }
        *value = *value * 10u + (uint32_t)(text[index] - '0');
    }
    return true;
}

static perf_exit digest(char **arguments, core_buf_t *out) {
    bool crc = strcmp(arguments[2], "crc") == 0;
    uint32_t rounds = 0;
    if ((!crc && strcmp(arguments[2], "words") != 0) || !number_of(arguments[3], 6u, &rounds)) {
        return say(out, usage_text, "", PERF_EXIT_USAGE);
    }
    for (size_t index = 0; index < sizeof digest_room; index++) {
        digest_room[index] = (unsigned char)(index * 131u + 7u);
    }
    core_buf_put_str(out, core_str_from_cstr("digest "));
    core_buf_put_u64(out, perf_digest_rounds(crc ? PERF_DIGEST_CRC : PERF_DIGEST_WORDS, digest_room, sizeof digest_room,
                                             rounds));
    core_buf_put_char(out, '\n');
    return PERF_EXIT_OK;
}

static bool group_of(int count, char **arguments) {
    uint32_t mebibytes = 0;
    drive_room.root = NULL;
    if (count < 6) {
        return true;
    }
    drive_room.root = number_of(arguments[5], 2u, &mebibytes) ? perf_wide_root(mebibytes << 20) : NULL;
    return drive_room.root != NULL;
}

static bool together_of(int count, char **arguments) {
    const char *text = count >= 5 ? arguments[4] : "1";
    if (text[0] < '1' || text[0] > (char)('0' + PERF_TOGETHER_MOST) || text[1] != '\0') {
        return false;
    }
    drive_room.together = (uint32_t)(text[0] - '0');
    return true;
}

static bool command_is(int count, char **arguments, const char *name) {
    return count >= 4 && count <= 6 && strcmp(arguments[1], name) == 0 && together_of(count, arguments) &&
           group_of(count, arguments);
}

static perf_exit drive_command(int count, char **arguments, core_buf_t *out) {
    if (command_is(count, arguments, "drive")) {
        return drive_real(arguments, out);
    }
    if (command_is(count, arguments, "sim")) {
        return drive_simulated(arguments, out);
    }
    return say(out, usage_text, "", PERF_EXIT_USAGE);
}

perf_exit perf_program(int count, char **arguments, core_buf_t *out) {
    if (arguments == NULL || out == NULL || count < 2) {
        return out == NULL ? PERF_EXIT_USAGE : say(out, usage_text, "", PERF_EXIT_USAGE);
    }
    if (count == 2 && strcmp(arguments[1], "entries") == 0) {
        return perf_entries_print(&plan_room, out) ? PERF_EXIT_OK : say(out, "the plan did not build", "", PERF_EXIT_FAIL);
    }
    if (count == 4 && strcmp(arguments[1], "digest") == 0) {
        return digest(arguments, out);
    }
    return drive_command(count, arguments, out);
}
