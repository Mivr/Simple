#include <string.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "tools/parity/old/parity_old.h"
#include "tools/parity/old/parity_old_program.h"
#include "tools/parity/old/src/old_files.h"

enum { SIM_STORE = PARITY_OLD_SIM_DATA + 1048576, DIRECTORY_MODE = 0700 };

static parity_old_runner runner;
static case_file file;
static char case_room[CASE_BYTES + 1];
static char transcript_room[PARITY_OLD_TRANSCRIPT_BYTES];
static _Alignas(16) unsigned char sim_store[SIM_STORE];
static simfs_t sim;
static posix_fs_t directory;
static posix_fs_t rows_directory;
static char case_directory[PARITY_OLD_PATH_BYTES];
static parity_outside_setup outside;
static bool outside_on;
static char outside_venue[PARITY_OUTSIDE_VENUE_BYTES + 1];
static char exchanges_room[PARITY_OLD_TRANSCRIPT_BYTES];
static core_buf_t exchanges;
static char rows_path[PARITY_OLD_PATH_BYTES];

static const char usage_text[] =
    "usage: parity_old run <case file> <directory> <transcript file>\n"
    "       parity_old sim <case file> <seed log or -> <transcript file> <log file>\n"
    "       parity_old outside <services 1-7> <venue file or -> <case file> <seed log or -> <transcript file> <log file>\n"
    "                          <exchanges file>\n"
    "       parity_old golden <directory>\n"
    "       parity_old seed <directory>\n";

static parity_old_exit say(core_buf_t *report, const char *lead, const char *detail, parity_old_exit code) {
    core_buf_put_str(report, core_str_from_cstr(lead));
    core_buf_put_str(report, core_str_from_cstr(detail));
    core_buf_put_char(report, '\n');
    return code;
}

static bool read_case(const char *path, core_buf_t *report) {
    size_t length = 0;
    if (!old_files_read(path, case_room, sizeof case_room, &length)) {
        say(report, "cannot read ", path, PARITY_OLD_EXIT_USAGE);
        return false;
    }
    if (case_read(&file, (core_str_t){case_room, length}, report) != CASE_OK) {
        core_buf_put_char(report, '\n');
        return false;
    }
    return old_files_directory_of(path, case_directory, sizeof case_directory);
}

static bool open_simulated(const char *seed) {
    size_t need = simfs_storage_bytes(PARITY_OLD_SIM_FILES, PARITY_OLD_SIM_DATA);
    if (need == 0 || need > sizeof sim_store || !simfs_init(&sim, sim_store, need, PARITY_OLD_SIM_FILES, PARITY_OLD_SIM_DATA)) {
        return false;
    }
    return strcmp(seed, "-") == 0 || old_files_load_log(simfs_port(&sim), seed);
}

static parity_old_exit finish(parity_old_rc result, core_buf_t *transcript, const char *path, core_buf_t *report) {
    if (!old_files_write(path, core_buf_str(transcript))) {
        return say(report, "cannot write ", path, PARITY_OLD_EXIT_USAGE);
    }
    if (result != PARITY_OLD_OK) {
        return say(report, "the case stopped: ", parity_old_rc_text(result), PARITY_OLD_EXIT_FAIL);
    }
    return PARITY_OLD_EXIT_OK;
}

static parity_old_rc run_case(ports_kfs_t files, core_buf_t *transcript) {
    parity_old_prepare(&runner, files, (parity_old_bodies){case_directory, old_files_body});
    if (outside_on && !parity_old_outside(&runner, &outside, &exchanges)) {
        return PARITY_OLD_E_ARG;
    }
    if (!core_buf_init(transcript, transcript_room, sizeof transcript_room)) {
        return PARITY_OLD_E_ARG;
    }
    return parity_old_run(&runner, &file, transcript);
}

static parity_old_exit run_real(char **arguments, core_buf_t *report) {
    core_buf_t transcript;
    parity_old_rc result;
    if (!read_case(arguments[2], report)) {
        return PARITY_OLD_EXIT_USAGE;
    }
    if (posix_fs_open(&directory, &posix_fs_sys_libc, NULL, arguments[3], DIRECTORY_MODE) != PORTS_KFS_OK) {
        return say(report, "cannot open the directory ", arguments[3], PARITY_OLD_EXIT_USAGE);
    }
    result = run_case(posix_fs_port(&directory), &transcript);
    posix_fs_close(&directory);
    return finish(result, &transcript, arguments[4], report);
}

static parity_old_exit run_simulated(char **arguments, core_buf_t *report) {
    core_buf_t transcript;
    parity_old_rc result;
    parity_old_exit code;
    if (!read_case(arguments[2], report)) {
        return PARITY_OLD_EXIT_USAGE;
    }
    if (!open_simulated(arguments[3])) {
        return say(report, "cannot load the seed log ", arguments[3], PARITY_OLD_EXIT_USAGE);
    }
    result = run_case(simfs_port(&sim), &transcript);
    code = finish(result, &transcript, arguments[4], report);
    if (old_files_has_log(simfs_port(&sim)) && !old_files_save_log(simfs_port(&sim), arguments[5])) {
        return say(report, "cannot write ", arguments[5], PARITY_OLD_EXIT_USAGE);
    }
    return code;
}

static parity_old_exit write_golden(char **arguments, core_buf_t *report) {
    parity_old_rc result;
    if (!old_files_join(arguments[2], core_str_from_cstr("rows"), rows_path, sizeof rows_path) || !open_simulated("-") ||
        posix_fs_open(&directory, &posix_fs_sys_libc, NULL, arguments[2], DIRECTORY_MODE) != PORTS_KFS_OK) {
        return say(report, "cannot open the directory ", arguments[2], PARITY_OLD_EXIT_USAGE);
    }
    if (posix_fs_open(&rows_directory, &posix_fs_sys_libc, NULL, rows_path, DIRECTORY_MODE) != PORTS_KFS_OK) {
        posix_fs_close(&directory);
        return say(report, "cannot open the directory ", rows_path, PARITY_OLD_EXIT_USAGE);
    }
    parity_old_prepare(&runner, simfs_port(&sim), (parity_old_bodies){NULL, NULL});
    result = parity_old_golden(&runner, posix_fs_port(&directory), posix_fs_port(&rows_directory));
    posix_fs_close(&rows_directory);
    posix_fs_close(&directory);
    return result == PARITY_OLD_OK ? PARITY_OLD_EXIT_OK : say(report, "golden: ", parity_old_rc_text(result), PARITY_OLD_EXIT_FAIL);
}

static parity_old_exit write_seed(char **arguments, core_buf_t *report) {
    parity_old_rc result;
    if (posix_fs_open(&directory, &posix_fs_sys_libc, NULL, arguments[2], DIRECTORY_MODE) != PORTS_KFS_OK) {
        return say(report, "cannot open the directory ", arguments[2], PARITY_OLD_EXIT_USAGE);
    }
    if (old_files_has_log(posix_fs_port(&directory))) {
        posix_fs_close(&directory);
        return say(report, "the directory already holds a log: ", arguments[2], PARITY_OLD_EXIT_USAGE);
    }
    parity_old_prepare(&runner, posix_fs_port(&directory), (parity_old_bodies){NULL, NULL});
    result = parity_old_seed(&runner);
    posix_fs_close(&directory);
    return result == PARITY_OLD_OK ? PARITY_OLD_EXIT_OK : say(report, "seed: ", parity_old_rc_text(result), PARITY_OLD_EXIT_FAIL);
}

static bool outside_from(const char *services_text, const char *venue_path) {
    uint32_t services = 0;
    size_t length = 0;
    if (!parity_outside_services_of(services_text, &services) || !core_buf_init(&exchanges, exchanges_room, sizeof exchanges_room)) {
        return false;
    }
    if (strcmp(venue_path, "-") != 0 && !old_files_read(venue_path, outside_venue, sizeof outside_venue, &length)) {
        return false;
    }
    outside_on = true;
    return parity_outside_setup_venue(&outside, services, (core_str_t){outside_venue, length});
}

static parity_old_exit run_outside(char **arguments, core_buf_t *report) {
    parity_old_exit code;
    if (!outside_from(arguments[2], arguments[3])) {
        return say(report, "cannot use the services or the venue file ", arguments[3], PARITY_OLD_EXIT_USAGE);
    }
    code = run_simulated(arguments + 2, report);
    if (!old_files_write(arguments[8], core_buf_str(&exchanges))) {
        return say(report, "cannot write ", arguments[8], PARITY_OLD_EXIT_USAGE);
    }
    return code;
}

static bool command_is(int count, char **arguments, const char *name, int wanted) {
    return count == wanted && strcmp(arguments[1], name) == 0;
}

static parity_old_exit other_command(int count, char **arguments, core_buf_t *report) {
    if (command_is(count, arguments, "golden", 3)) {
        return write_golden(arguments, report);
    }
    if (command_is(count, arguments, "seed", 3)) {
        return write_seed(arguments, report);
    }
    return say(report, usage_text, "", PARITY_OLD_EXIT_USAGE);
}

parity_old_exit parity_old_program(int count, char **arguments, core_buf_t *report) {
    if (arguments == NULL || count < 2) {
        return say(report, usage_text, "", PARITY_OLD_EXIT_USAGE);
    }
    if (command_is(count, arguments, "run", 5)) {
        return run_real(arguments, report);
    }
    if (command_is(count, arguments, "sim", 6)) {
        return run_simulated(arguments, report);
    }
    if (command_is(count, arguments, "outside", 9)) {
        return run_outside(arguments, report);
    }
    return other_command(count, arguments, report);
}
