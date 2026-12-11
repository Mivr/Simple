#include "tools/parity/cases/icash/iccase_new.h"

#include <string.h>

#include "apps/club/app/club_app.h"
#include "tools/dump/new/money/dump_money.h"

static const char initial_head[] = "initial ";
static const char icash_service[] = "icash";

static iccase_new_rc read_case(iccase_new_work *work, const iccase_def *def) {
    core_buf_t why;
    if (!core_buf_init(&why, work->why_room, sizeof work->why_room)) return ICCASE_NEW_ARG;
    return case_read(&work->file, iccase_text(def), &why) == CASE_OK ? ICCASE_NEW_OK : ICCASE_NEW_TEXT;
}

static bool open_store(iccase_new_work *work) {
    unsigned char *store = work->store != NULL ? work->store : work->files_store;
    size_t store_bytes = work->store != NULL ? work->store_bytes : sizeof work->files_store;
    size_t disk = work->disk_bytes != 0 ? work->disk_bytes : parity_new_disk_bytes();
    return simfs_init(&work->files, store, store_bytes, ICCASE_NEW_FILES, disk);
}

static iccase_new_rc open_files(iccase_new_work *work, const iccase_def *def) {
    if (!open_store(work)) return ICCASE_NEW_FILES_FAILED;
    parity_new_prepare(&work->runner, simfs_port(&work->files), (parity_new_bodies){NULL, iccase_body});
    if (!parity_outside_setup_venue(&work->setup, def->services, iccase_venue())) return ICCASE_NEW_ARG;
    if (!core_buf_init(&work->exchanges, work->exchange_room, sizeof work->exchange_room)) return ICCASE_NEW_ARG;
    if (!parity_new_outside(&work->runner, &work->setup, &work->exchanges)) return ICCASE_NEW_ARG;
    return parity_new_outside_blobs(&work->runner, work->blob_store, sizeof work->blob_store) ? ICCASE_NEW_OK
                                                                                                : ICCASE_NEW_ARG;
}

static bool derived_only(core_str_t line) {
    char key[ICCASE_KEY_BYTES];
    size_t length = line.len < sizeof key - 1u ? line.len : sizeof key - 1u;
    memcpy(key, line.ptr, length);
    key[length] = 0;
    return dump_new_has_no_old_line(key);
}

static bool take_line(void *context, core_str_t line) {
    iccase_new_work *work = context;
    if (derived_only(line) || core_str_starts_with(line, core_str_from_cstr(initial_head))) return true;
    core_buf_put_str(&work->dump, line);
    core_buf_put_char(&work->dump, '\n');
    return !core_buf_overflow(&work->dump);
}

static dump_new_config dump_config(iccase_new_work *work) {
    dump_new_config config;
    memset(&config, 0, sizeof config);
    config.application = &club_application;
    config.files = simfs_port(&work->files);
    config.file_name = parity_new_file_name();
    config.tables = club_host.tables;
    config.memory = work->replay_memory;
    config.memory_bytes = sizeof work->replay_memory;
    config.scratch = club_host.scratch;
    config.scratch_bytes = club_host.scratch_bytes;
    config.group_bytes = club_host.group_bytes;
    config.window_bytes = club_host.window_bytes;
    config.sink = (dump_new_sink){work, take_line};
    config.work = &work->dump_work;
    config.families = DUMP_NEW_VENUE | DUMP_NEW_NOTIFY | DUMP_NEW_MONEY;
    config.money = dump_money_print;
    return config;
}

static iccase_new_rc dump_all(iccase_new_work *work) {
    dump_new_report report;
    dump_new_config config;
    if (!core_buf_init(&work->dump, work->dump_room, sizeof work->dump_room)) return ICCASE_NEW_ARG;
    config = dump_config(work);
    if (dump_new_run(&config, &report) != DUMP_NEW_OK) return ICCASE_NEW_DUMP;
    iccase_put_exchanges(&work->dump, core_buf_str(&work->exchanges));
    return core_buf_overflow(&work->dump) || core_buf_overflow(&work->exchanges) ? ICCASE_NEW_DUMP : ICCASE_NEW_OK;
}

iccase_new_rc iccase_new_run(iccase_new_work *work, const iccase_def *def) {
    iccase_new_rc result;
    if (work == NULL || def == NULL) return ICCASE_NEW_ARG;
    result = read_case(work, def);
    if (result == ICCASE_NEW_OK) result = open_files(work, def);
    if (result != ICCASE_NEW_OK) return result;
    if (!core_buf_init(&work->transcript, work->transcript_room, sizeof work->transcript_room)) return ICCASE_NEW_ARG;
    work->run_result = parity_new_run(&work->runner, &work->file, &work->transcript);
    return work->run_result == PARITY_NEW_OK ? dump_all(work) : ICCASE_NEW_STOPPED;
}

static bool watch(iccase_new_work *work, const iccase_crash_at *crash_at) {
    parity_new_runner *runner = &work->runner;
    if (!parity_new_crash_place(runner, &work->files)) return false;
    if (!parity_new_crash_watch(runner, icash_service, core_str_from_cstr(crash_at->operation))) return false;
    return crash_at->die_at == 0 || parity_new_crash_arm(runner, crash_at->die_at);
}

iccase_new_rc iccase_new_crash(iccase_new_work *work, const iccase_def *def, const iccase_crash_at *crash_at) {
    iccase_new_rc result;
    if (work == NULL || def == NULL || crash_at == NULL || crash_at->operation == NULL) return ICCASE_NEW_ARG;
    result = read_case(work, def);
    if (result == ICCASE_NEW_OK) result = open_files(work, def);
    if (result != ICCASE_NEW_OK) return result;
    if (!watch(work, crash_at)) return ICCASE_NEW_ARG;
    if (!core_buf_init(&work->transcript, work->transcript_room, sizeof work->transcript_room)) return ICCASE_NEW_ARG;
    work->run_result = parity_new_run(&work->runner, &work->file, &work->transcript);
    return work->run_result == PARITY_NEW_OK ? ICCASE_NEW_OK : ICCASE_NEW_STOPPED;
}

iccase_new_rc iccase_new_converted(iccase_new_work *work, const iccase_def *def, core_str_t old_log) {
    iccase_new_rc result;
    if (work == NULL || def == NULL || old_log.len == 0) return ICCASE_NEW_ARG;
    result = read_case(work, def);
    if (result == ICCASE_NEW_OK) result = open_files(work, def);
    if (result != ICCASE_NEW_OK) return result;
    if (!iccase_new_seed(&work->runner, old_log)) return ICCASE_NEW_SEED;
    if (!core_buf_init(&work->transcript, work->transcript_room, sizeof work->transcript_room)) return ICCASE_NEW_ARG;
    work->run_result = parity_new_run(&work->runner, &work->file, &work->transcript);
    return work->run_result == PARITY_NEW_OK ? ICCASE_NEW_OK : ICCASE_NEW_STOPPED;
}

iccase_block iccase_new_block(const iccase_new_work *work) {
    return (iccase_block){core_buf_str(&work->transcript), core_buf_str(&work->dump)};
}

iccase_scan_rc iccase_new_scan(iccase_new_work *work, bool lake) {
    ports_kfs_t files = simfs_port(&work->files);
    if (lake) return iccase_scan_lake(&work->scan, files, parity_new_file_name(), work->setup.services);
    return iccase_scan_raw(&work->scan, files, parity_new_file_name(), work->setup.services);
}

uint64_t iccase_new_file_bytes(iccase_new_work *work) {
    ports_kfs_t files = simfs_port(&work->files);
    char *room = work->scan.window;
    size_t count = 0;
    uint64_t total = 0;
    do {
        if (files.ops->read_at(files.ctx, parity_new_file_name(), total, room, sizeof work->scan.window, &count) !=
            PORTS_KFS_OK) {
            return 0;
        }
        total += count;
    } while (count > 0);
    return total;
}

const char *iccase_new_rc_text(iccase_new_rc result) {
    static const char *const texts[] = {"ok", "bad argument", "the case text is not a case", "the files did not open",
                                        "the new runner stopped", "the new dump failed",
                                        "the old log was not converted"};
    return (size_t)result < sizeof texts / sizeof texts[0] ? texts[result] : "unknown";
}
