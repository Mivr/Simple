#include "tools/dump/new/money/dump_money.h"
#include "tools/parity/cases/invoices/ivcase_new.h"

#include <string.h>

#include "apps/club/app/club_app.h"

enum { KEY_ROOM = 64 };

static ivcase_new_rc read_case(ivcase_new_work *work, core_str_t text) {
    core_buf_t why;
    if (!core_buf_init(&why, work->why_room, sizeof work->why_room)) {
        return IVCASE_NEW_ARG;
    }
    return case_read(&work->file, text, &why) == CASE_OK ? IVCASE_NEW_OK : IVCASE_NEW_TEXT;
}

static ivcase_new_rc open_files(ivcase_new_work *work, ivcase_seed seed) {
    core_str_t log;
    if (!simfs_init(&work->files, work->files_store, sizeof work->files_store, IVCASE_NEW_FILES, parity_new_disk_bytes())) {
        return IVCASE_NEW_FILES_FAILED;
    }
    parity_new_prepare(&work->runner, simfs_port(&work->files), (parity_new_bodies){NULL, NULL});
    if (ivcase_seed_log(seed, &log) && !ivcase_new_seed(&work->runner, log)) {
        return IVCASE_NEW_SEED;
    }
    return IVCASE_NEW_OK;
}

static bool derived_only(core_str_t line) {
    char key[KEY_ROOM];
    size_t length = line.len < sizeof key - 1u ? line.len : sizeof key - 1u;
    memcpy(key, line.ptr, length);
    key[length] = 0;
    return dump_new_has_no_old_line(key);
}

static bool take_line(void *context, core_str_t line) {
    ivcase_new_work *work = context;
    if (derived_only(line)) {
        return true;
    }
    if (core_str_starts_with(line, core_str_from_cstr("initial "))) {
        work->initial_lines++;
        return true;
    }
    if (line.len + 1u > sizeof work->dump_room - work->dump_length) {
        work->dump_overflow = true;
        return false;
    }
    memcpy(work->dump_room + work->dump_length, line.ptr, line.len);
    work->dump_room[work->dump_length + line.len] = '\n';
    work->dump_length += line.len + 1u;
    return true;
}

static dump_new_config dump_config(ivcase_new_work *work) {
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

static ivcase_new_rc run_steps(ivcase_new_work *work) {
    dump_new_report report;
    dump_new_config config;
    if (!core_buf_init(&work->transcript, work->transcript_room, sizeof work->transcript_room)) {
        return IVCASE_NEW_ARG;
    }
    work->run_result = parity_new_run(&work->runner, &work->file, &work->transcript);
    if (work->run_result != PARITY_NEW_OK) {
        return IVCASE_NEW_STOPPED;
    }
    work->dump_length = 0;
    work->initial_lines = 0;
    work->dump_overflow = false;
    config = dump_config(work);
    return dump_new_run(&config, &report) == DUMP_NEW_OK ? IVCASE_NEW_OK : IVCASE_NEW_DUMP;
}

ivcase_new_rc ivcase_new_run_text(ivcase_new_work *work, ivcase_seed seed, core_str_t text) {
    ivcase_new_rc result = read_case(work, text);
    if (result == IVCASE_NEW_OK) {
        result = open_files(work, seed);
    }
    return result == IVCASE_NEW_OK ? run_steps(work) : result;
}

ivcase_new_rc ivcase_new_run(ivcase_new_work *work, const ivcase_def *def) {
    if (work == NULL || def == NULL || !core_buf_init(&work->text, work->text_room, sizeof work->text_room)) {
        return IVCASE_NEW_ARG;
    }
    if (!ivcase_case_text(def, &work->text)) {
        return IVCASE_NEW_TEXT;
    }
    return ivcase_new_run_text(work, def->seed, core_buf_str(&work->text));
}

ivcase_block ivcase_new_block(const ivcase_new_work *work) {
    return (ivcase_block){core_buf_str(&work->transcript), {work->dump_room, work->dump_length}};
}

const char *ivcase_new_rc_text(ivcase_new_rc result) {
    static const char *const texts[] = {"ok", "bad argument", "the case text is not a case", "the files did not open",
                                        "the seed log was refused", "the new runner stopped", "the new dump failed"};
    return (size_t)result < sizeof texts / sizeof texts[0] ? texts[result] : "unknown";
}
