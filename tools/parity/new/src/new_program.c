#include <string.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "tools/parity/new/parity_new.h"
#include "tools/parity/new/parity_new_program.h"
#include "tools/parity/new/src/new_files.h"

enum {
    SIM_STORE = PARITY_NEW_KIT_DATA + 1048576,
    OLD_STORE = PARITY_NEW_OLD_DATA + 1048576,
    DIRECTORY_MODE = 0700,
    GIVEN_BYTES = 32768
};

static parity_new_runner runner;
static case_file file;
static char case_room[CASE_BYTES + 1];
static char transcript_room[PARITY_NEW_TRANSCRIPT_BYTES];
static _Alignas(16) unsigned char sim_store[SIM_STORE];
static _Alignas(16) unsigned char old_store[OLD_STORE];
static simfs_t sim;
static simfs_t old_sim;
static posix_fs_t directory;
static char case_directory[PARITY_NEW_PATH_BYTES];
static parity_outside_setup outside;
static bool outside_on;
static char outside_venue[PARITY_OUTSIDE_VENUE_BYTES + 1];
static _Alignas(16) unsigned char outside_blobs[PARITY_NEW_BLOB_STORE_BYTES];
static char exchanges_room[PARITY_NEW_TRANSCRIPT_BYTES];
static core_buf_t exchanges;
static char given_room[GIVEN_BYTES];
static core_str_t given;
static char all_services[] = "7";
static char no_venue[] = "-";

static const char old_log_name[] = "club.dlog";

static const char usage_text[] =
    "usage: parity_new run <case file> <directory> <transcript file>\n"
    "       parity_new sim <case file> <seed log or -> <transcript file> <event file>\n"
    "       parity_new outside <services 1-7> <venue file or -> <case file> <seed log or -> <transcript file> <event file>\n"
    "                          <exchanges file>\n"
    "       parity_new recorded <credentials file> <case file> <converted event file> <transcript file> <event file>\n"
    "                           <exchanges file>\n";

static parity_new_exit say(core_buf_t *report, const char *lead, const char *detail, parity_new_exit code) {
    core_buf_put_str(report, core_str_from_cstr(lead));
    core_buf_put_str(report, core_str_from_cstr(detail));
    core_buf_put_char(report, '\n');
    return code;
}

static core_str_t old_name(void) {
    return (core_str_t){old_log_name, sizeof old_log_name - 1u};
}

static bool read_case(const char *path, core_buf_t *report) {
    size_t length = 0;
    if (!new_files_read(path, case_room, sizeof case_room, &length)) {
        say(report, "cannot read ", path, PARITY_NEW_EXIT_USAGE);
        return false;
    }
    if (case_read(&file, (core_str_t){case_room, length}, report) != CASE_OK) {
        core_buf_put_char(report, '\n');
        return false;
    }
    return new_files_directory_of(path, case_directory, sizeof case_directory);
}

static parity_new_rc seed_if_old(ports_kfs_t old_files) {
    if (new_files_has(runner.files, parity_new_file_name()) || !new_files_has(old_files, old_name())) {
        return PARITY_NEW_OK;
    }
    return parity_new_seed(&runner, old_files, old_name());
}

static parity_new_rc run_case(ports_kfs_t files, ports_kfs_t old_files, core_buf_t *transcript) {
    parity_new_rc result;
    parity_new_prepare(&runner, files, (parity_new_bodies){case_directory, new_files_body});
    if (outside_on && (!parity_new_outside(&runner, &outside, &exchanges) ||
                       !parity_new_outside_blobs(&runner, outside_blobs, sizeof outside_blobs))) {
        return PARITY_NEW_E_ARG;
    }
    runner.given_credentials = given;
    if (!core_buf_init(transcript, transcript_room, sizeof transcript_room)) {
        return PARITY_NEW_E_ARG;
    }
    result = seed_if_old(old_files);
    return result == PARITY_NEW_OK ? parity_new_run(&runner, &file, transcript) : result;
}

static parity_new_exit finish(parity_new_rc result, core_buf_t *transcript, const char *path, core_buf_t *report) {
    if (!new_files_write(path, core_buf_str(transcript))) {
        return say(report, "cannot write ", path, PARITY_NEW_EXIT_USAGE);
    }
    if (result != PARITY_NEW_OK) {
        return say(report, "the case stopped: ", parity_new_rc_text(result), PARITY_NEW_EXIT_FAIL);
    }
    return PARITY_NEW_EXIT_OK;
}

static parity_new_exit run_real(char **arguments, core_buf_t *report) {
    core_buf_t transcript;
    parity_new_rc result;
    ports_kfs_t files;
    if (!read_case(arguments[2], report)) {
        return PARITY_NEW_EXIT_USAGE;
    }
    if (posix_fs_open(&directory, &posix_fs_sys_libc, NULL, arguments[3], DIRECTORY_MODE) != PORTS_KFS_OK) {
        return say(report, "cannot open the directory ", arguments[3], PARITY_NEW_EXIT_USAGE);
    }
    files = posix_fs_port(&directory);
    result = run_case(files, files, &transcript);
    posix_fs_close(&directory);
    return finish(result, &transcript, arguments[4], report);
}

static bool open_simulated(const char *seed) {
    size_t disk = parity_new_disk_bytes();
    size_t need = disk == 0 ? 0 : simfs_storage_bytes(PARITY_NEW_SIM_FILES, disk);
    size_t old_need = simfs_storage_bytes(PARITY_NEW_OLD_FILES, PARITY_NEW_OLD_DATA);
    if (need == 0 || need > sizeof sim_store || old_need == 0 || old_need > sizeof old_store) {
        return false;
    }
    if (!simfs_init(&sim, sim_store, need, PARITY_NEW_SIM_FILES, disk) ||
        !simfs_init(&old_sim, old_store, old_need, PARITY_NEW_OLD_FILES, PARITY_NEW_OLD_DATA)) {
        return false;
    }
    return strcmp(seed, "-") == 0 || new_files_load(simfs_port(&old_sim), old_name(), seed);
}

static parity_new_exit run_simulated(char **arguments, core_buf_t *report) {
    core_buf_t transcript;
    parity_new_rc result;
    parity_new_exit code;
    if (!read_case(arguments[2], report)) {
        return PARITY_NEW_EXIT_USAGE;
    }
    if (!open_simulated(arguments[3])) {
        return say(report, "cannot load the seed log ", arguments[3], PARITY_NEW_EXIT_USAGE);
    }
    result = run_case(simfs_port(&sim), simfs_port(&old_sim), &transcript);
    code = finish(result, &transcript, arguments[4], report);
    if (new_files_has(simfs_port(&sim), parity_new_file_name()) &&
        !new_files_save(simfs_port(&sim), parity_new_file_name(), arguments[5])) {
        return say(report, "cannot write ", arguments[5], PARITY_NEW_EXIT_USAGE);
    }
    return code;
}

static bool outside_from(const char *services_text, const char *venue_path) {
    uint32_t services = 0;
    size_t length = 0;
    if (!parity_outside_services_of(services_text, &services) || !core_buf_init(&exchanges, exchanges_room, sizeof exchanges_room)) {
        return false;
    }
    if (strcmp(venue_path, "-") != 0 && !new_files_read(venue_path, outside_venue, sizeof outside_venue, &length)) {
        return false;
    }
    outside_on = true;
    return parity_outside_setup_venue(&outside, services, (core_str_t){outside_venue, length});
}

static parity_new_exit run_outside(char **arguments, core_buf_t *report) {
    parity_new_exit code;
    if (!outside_from(arguments[2], arguments[3])) {
        return say(report, "cannot use the services or the venue file ", arguments[3], PARITY_NEW_EXIT_USAGE);
    }
    code = run_simulated(arguments + 2, report);
    if (!new_files_write(arguments[8], core_buf_str(&exchanges))) {
        return say(report, "cannot write ", arguments[8], PARITY_NEW_EXIT_USAGE);
    }
    return code;
}

static void report_lines(core_buf_t *report) {
    for (uint32_t index = 0; index < hostsim_line_count(&runner.sim); index++) {
        const hostsim_line *line = hostsim_line_at(&runner.sim, index);
        if (line == NULL || strstr(line->text, "https: ") == NULL) continue;
        say(report, "line: ", line->text, PARITY_NEW_EXIT_OK);
    }
}

static parity_new_exit recorded_verdict(parity_new_exit code, core_buf_t *report) {
    bool refused = hostsim_said(&runner.sim, "answer refused") > 0;
    refused = refused || hostsim_said(&runner.sim, "could not be filled") > 0;
    report_lines(report);
    core_buf_put_str(report, core_str_from_cstr("recorded: answers left "));
    core_buf_put_u64(report, runner.outside_queue.count);
    core_buf_put_str(report, core_str_from_cstr(", requests unanswered "));
    core_buf_put_u64(report, runner.counts.unanswered);
    core_buf_put_str(report, core_str_from_cstr(refused ? ", an answer was refused\n" : ", no answer refused\n"));
    if (code != PARITY_NEW_EXIT_OK) return code;
    return refused || runner.outside_queue.count > 0 ? PARITY_NEW_EXIT_FAIL : PARITY_NEW_EXIT_OK;
}

static void put_route_symbol(core_buf_t *routes, char symbol, uint32_t *spaces) {
    if (symbol == '\n') {
        if (*spaces < 4) core_buf_put_char(routes, symbol);
        *spaces = 0;
        return;
    }
    if (symbol == ' ') (*spaces)++;
    if (*spaces == 4 && symbol == ' ') core_buf_put_char(routes, '\n');
    if (*spaces < 4) core_buf_put_char(routes, symbol);
}

static bool write_routes(const char *path) {
    core_str_t log = core_buf_str(&exchanges);
    core_buf_t routes;
    uint32_t spaces = 0;
    if (!core_buf_init(&routes, transcript_room, sizeof transcript_room)) return false;
    for (size_t index = 0; index < log.len; index++) put_route_symbol(&routes, log.ptr[index], &spaces);
    return !core_buf_overflow(&routes) && new_files_write(path, core_buf_str(&routes));
}

static parity_new_exit recorded_case(char **arguments, core_buf_t *report) {
    core_buf_t transcript;
    parity_new_exit code;
    if (!read_case(arguments[3], report)) return PARITY_NEW_EXIT_USAGE;
    if (!open_simulated(no_venue) || !new_files_load(simfs_port(&sim), parity_new_file_name(), arguments[4])) {
        return say(report, "cannot load the converted file ", arguments[4], PARITY_NEW_EXIT_USAGE);
    }
    code = finish(run_case(simfs_port(&sim), simfs_port(&old_sim), &transcript), &transcript, arguments[5], report);
    if (new_files_has(simfs_port(&sim), parity_new_file_name()) &&
        !new_files_save(simfs_port(&sim), parity_new_file_name(), arguments[6])) {
        return say(report, "cannot write ", arguments[6], PARITY_NEW_EXIT_USAGE);
    }
    return code;
}

static parity_new_exit run_recorded(char **arguments, core_buf_t *report) {
    size_t length = 0;
    parity_new_exit code;
    if (!new_files_read(arguments[2], given_room, sizeof given_room, &length) || length == 0) {
        return say(report, "cannot read the credentials file ", arguments[2], PARITY_NEW_EXIT_USAGE);
    }
    given = (core_str_t){given_room, length};
    if (!outside_from(all_services, no_venue)) {
        return say(report, "cannot set up the services", "", PARITY_NEW_EXIT_USAGE);
    }
    code = recorded_verdict(recorded_case(arguments, report), report);
    if (!write_routes(arguments[7])) {
        return say(report, "cannot write ", arguments[7], PARITY_NEW_EXIT_USAGE);
    }
    return code;
}

static bool command_is(int count, char **arguments, const char *name, int wanted) {
    return count == wanted && strcmp(arguments[1], name) == 0;
}

parity_new_exit parity_new_program(int count, char **arguments, core_buf_t *report) {
    if (arguments == NULL || count < 2) {
        return say(report, usage_text, "", PARITY_NEW_EXIT_USAGE);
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
    if (command_is(count, arguments, "recorded", 8)) {
        return run_recorded(arguments, report);
    }
    return say(report, usage_text, "", PARITY_NEW_EXIT_USAGE);
}
