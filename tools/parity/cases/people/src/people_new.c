#include "tools/parity/cases/people/people_new.h"

#include <string.h>

#include "apps/club/app/club_app.h"
#include "tools/dump/new/golden/seed_log.h"

enum { LOG_MODE = 0600 };

static const char old_log_name[] = "club.dlog";

static people_new_rc read_case(people_new_work *work, const people_case_def *def) {
    core_buf_t why;
    if (!core_buf_init(&work->text, work->text_room, sizeof work->text_room) ||
        !core_buf_init(&why, work->why_room, sizeof work->why_room)) {
        return PEOPLE_NEW_ARG;
    }
    if (!people_case_text(def, &work->text)) {
        return PEOPLE_NEW_TEXT;
    }
    return case_read(&work->file, core_buf_str(&work->text), &why) == CASE_OK ? PEOPLE_NEW_OK : PEOPLE_NEW_TEXT;
}

static bool seed_files(people_new_work *work) {
    ports_kfs_t old_files = simfs_port(&work->old_files);
    core_str_t name = core_str_from_cstr(old_log_name);
    if (!simfs_init(&work->old_files, work->old_store, sizeof work->old_store, PEOPLE_NEW_OLD_FILES, PEOPLE_NEW_OLD_DATA_BYTES)) {
        return false;
    }
    if (old_files.ops->replace(old_files.ctx, name, golden_seed_log, golden_seed_log_len, LOG_MODE) != PORTS_KFS_OK) {
        return false;
    }
    return parity_new_seed(&work->runner, old_files, name) == PARITY_NEW_OK;
}

static people_new_rc open_files(people_new_work *work, const people_case_def *def) {
    if (!simfs_init(&work->files, work->files_store, sizeof work->files_store, PEOPLE_NEW_FILES, parity_new_disk_bytes())) {
        return PEOPLE_NEW_FILES_FAILED;
    }
    parity_new_prepare(&work->runner, simfs_port(&work->files), (parity_new_bodies){NULL, NULL});
    if (def->seed == PEOPLE_SEED_FULL && !seed_files(work)) {
        return PEOPLE_NEW_SEED;
    }
    return PEOPLE_NEW_OK;
}

static bool take_line(void *context, core_str_t line) {
    people_new_work *work = context;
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

static dump_new_config dump_config(people_new_work *work) {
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
    return config;
}

static people_new_rc run_steps(people_new_work *work) {
    dump_new_report report;
    dump_new_config config;
    if (!core_buf_init(&work->transcript, work->transcript_room, sizeof work->transcript_room)) {
        return PEOPLE_NEW_ARG;
    }
    if (parity_new_run(&work->runner, &work->file, &work->transcript) != PARITY_NEW_OK) {
        return PEOPLE_NEW_STOPPED;
    }
    work->dump_length = 0;
    work->initial_lines = 0;
    work->dump_overflow = false;
    config = dump_config(work);
    return dump_new_run(&config, &report) == DUMP_NEW_OK ? PEOPLE_NEW_OK : PEOPLE_NEW_DUMP;
}

people_new_rc people_new_run(people_new_work *work, const people_case_def *def) {
    people_new_rc result;
    if (work == NULL || def == NULL) {
        return PEOPLE_NEW_ARG;
    }
    result = read_case(work, def);
    if (result == PEOPLE_NEW_OK) {
        result = open_files(work, def);
    }
    return result == PEOPLE_NEW_OK ? run_steps(work) : result;
}

people_block people_new_block(const people_new_work *work) {
    return (people_block){core_buf_str(&work->transcript), {work->dump_room, work->dump_length}};
}

const char *people_new_rc_text(people_new_rc result) {
    static const char *const texts[] = {"ok", "bad argument", "the case text is not a case", "the files did not open",
                                        "the seed log was refused", "the new runner stopped", "the new dump failed"};
    return (size_t)result < sizeof texts / sizeof texts[0] ? texts[result] : "unknown";
}
