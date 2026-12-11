#include "tools/parity/cases/sync/sycase_new.h"

#include <string.h>

#include "apps/club/app/club_app.h"
#include "tools/dump/new/money/dump_money.h"

static const char initial_head[] = "initial ";

static sycase_new_rc read_case(sycase_new_work *work, const sycase_def *def) {
    core_buf_t why;
    if (!core_buf_init(&why, work->why_room, sizeof work->why_room)) return SYCASE_NEW_ARG;
    return case_read(&work->file, sycase_text(def), &why) == CASE_OK ? SYCASE_NEW_OK : SYCASE_NEW_TEXT;
}

static bool open_store(sycase_new_work *work) {
    unsigned char *store = work->store != NULL ? work->store : work->files_store;
    size_t store_bytes = work->store != NULL ? work->store_bytes : sizeof work->files_store;
    size_t disk = work->disk_bytes != 0 ? work->disk_bytes : parity_new_disk_bytes();
    return simfs_init(&work->files, store, store_bytes, SYCASE_NEW_FILES, disk);
}

static sycase_new_rc open_files(sycase_new_work *work, const sycase_def *def) {
    if (!open_store(work)) return SYCASE_NEW_FILES_FAILED;
    parity_new_prepare(&work->runner, simfs_port(&work->files), (parity_new_bodies){NULL, sycase_body});
    if (!parity_outside_setup_venue(&work->setup, def->services, sycase_venue())) return SYCASE_NEW_ARG;
    if (!core_buf_init(&work->exchanges, work->exchange_room, sizeof work->exchange_room)) return SYCASE_NEW_ARG;
    if (!parity_new_outside(&work->runner, &work->setup, &work->exchanges)) return SYCASE_NEW_ARG;
    return parity_new_outside_blobs(&work->runner, work->blob_store, sizeof work->blob_store) ? SYCASE_NEW_OK
                                                                                                : SYCASE_NEW_ARG;
}

static bool derived_only(core_str_t line) {
    char key[SYCASE_KEY_BYTES];
    size_t length = line.len < sizeof key - 1u ? line.len : sizeof key - 1u;
    memcpy(key, line.ptr, length);
    key[length] = 0;
    return dump_new_has_no_old_line(key);
}

static bool take_line(void *context, core_str_t line) {
    sycase_new_work *work = context;
    if (derived_only(line) || core_str_starts_with(line, core_str_from_cstr(initial_head))) return true;
    core_buf_put_str(&work->dump, line);
    core_buf_put_char(&work->dump, '\n');
    return !core_buf_overflow(&work->dump);
}

static dump_new_config dump_config(sycase_new_work *work) {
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

static sycase_new_rc dump_all(sycase_new_work *work) {
    dump_new_report report;
    dump_new_config config;
    if (!core_buf_init(&work->dump, work->dump_room, sizeof work->dump_room)) return SYCASE_NEW_ARG;
    config = dump_config(work);
    if (dump_new_run(&config, &report) != DUMP_NEW_OK) return SYCASE_NEW_DUMP;
    sycase_put_exchanges(&work->dump, core_buf_str(&work->exchanges));
    return core_buf_overflow(&work->dump) || core_buf_overflow(&work->exchanges) ? SYCASE_NEW_DUMP : SYCASE_NEW_OK;
}

sycase_new_rc sycase_new_run(sycase_new_work *work, const sycase_def *def) {
    sycase_new_rc result;
    if (work == NULL || def == NULL) return SYCASE_NEW_ARG;
    result = read_case(work, def);
    if (result == SYCASE_NEW_OK) result = open_files(work, def);
    if (result != SYCASE_NEW_OK) return result;
    if (!core_buf_init(&work->transcript, work->transcript_room, sizeof work->transcript_room)) return SYCASE_NEW_ARG;
    work->run_result = parity_new_run(&work->runner, &work->file, &work->transcript);
    return work->run_result == PARITY_NEW_OK ? dump_all(work) : SYCASE_NEW_STOPPED;
}

sycase_block sycase_new_block(const sycase_new_work *work) {
    return (sycase_block){core_buf_str(&work->transcript), core_buf_str(&work->dump)};
}

sycase_scan_rc sycase_new_scan(sycase_new_work *work, bool lake) {
    ports_kfs_t files = simfs_port(&work->files);
    if (lake) return sycase_scan_lake(&work->scan, files, parity_new_file_name(), work->setup.services);
    return sycase_scan_raw(&work->scan, files, parity_new_file_name(), work->setup.services);
}

const char *sycase_new_rc_text(sycase_new_rc result) {
    static const char *const texts[] = {"ok", "bad argument", "the case text is not a case", "the files did not open",
                                        "the new runner stopped", "the new dump failed"};
    return (size_t)result < sizeof texts / sizeof texts[0] ? texts[result] : "unknown";
}
