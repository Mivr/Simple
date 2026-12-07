#include "tools/parity/cases/labour/lbcase_new.h"

#include <string.h>

#include "apps/club/app/club_app.h"

enum { LOG_MODE = 0600, KEY_ROOM = 64 };

static const char old_log_name[] = "club.dlog";

static lbcase_new_rc read_case(lbcase_new_work *work, core_str_t text) {
    core_buf_t why;
    if (!core_buf_init(&why, work->why_room, sizeof work->why_room)) {
        return LBCASE_NEW_ARG;
    }
    return case_read(&work->file, text, &why) == CASE_OK ? LBCASE_NEW_OK : LBCASE_NEW_TEXT;
}

static bool seed_files(lbcase_new_work *work, core_str_t log) {
    ports_kfs_t old_files = simfs_port(&work->old_files);
    core_str_t name = core_str_from_cstr(old_log_name);
    if (!simfs_init(&work->old_files, work->old_store, sizeof work->old_store, LBCASE_NEW_OLD_FILES, LBCASE_NEW_OLD_DATA_BYTES)) {
        return false;
    }
    if (old_files.ops->replace(old_files.ctx, name, (const unsigned char *)log.ptr, log.len, LOG_MODE) != PORTS_KFS_OK) {
        return false;
    }
    return parity_new_seed(&work->runner, old_files, name) == PARITY_NEW_OK;
}

static lbcase_new_rc open_files(lbcase_new_work *work, lbcase_seed seed) {
    core_str_t log;
    if (!simfs_init(&work->files, work->files_store, sizeof work->files_store, LBCASE_NEW_FILES, parity_new_disk_bytes())) {
        return LBCASE_NEW_FILES_FAILED;
    }
    parity_new_prepare(&work->runner, simfs_port(&work->files), (parity_new_bodies){NULL, NULL});
    if (lbcase_seed_log(seed, &log) && !seed_files(work, log)) {
        return LBCASE_NEW_SEED;
    }
    return LBCASE_NEW_OK;
}

static bool derived_only(core_str_t line) {
    char key[KEY_ROOM];
    size_t length = line.len < sizeof key - 1u ? line.len : sizeof key - 1u;
    memcpy(key, line.ptr, length);
    key[length] = 0;
    return dump_new_has_no_old_line(key);
}

static bool take_line(void *context, core_str_t line) {
    lbcase_new_work *work = context;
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

static dump_new_config dump_config(lbcase_new_work *work) {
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
    config.families = DUMP_NEW_VENUE;
    return config;
}

static lbcase_new_rc run_steps(lbcase_new_work *work) {
    dump_new_report report;
    dump_new_config config;
    if (!core_buf_init(&work->transcript, work->transcript_room, sizeof work->transcript_room)) {
        return LBCASE_NEW_ARG;
    }
    if (parity_new_run(&work->runner, &work->file, &work->transcript) != PARITY_NEW_OK) {
        return LBCASE_NEW_STOPPED;
    }
    work->dump_length = 0;
    work->initial_lines = 0;
    work->dump_overflow = false;
    config = dump_config(work);
    return dump_new_run(&config, &report) == DUMP_NEW_OK ? LBCASE_NEW_OK : LBCASE_NEW_DUMP;
}

lbcase_new_rc lbcase_new_run_text(lbcase_new_work *work, lbcase_seed seed, core_str_t text) {
    lbcase_new_rc result = read_case(work, text);
    if (result == LBCASE_NEW_OK) {
        result = open_files(work, seed);
    }
    return result == LBCASE_NEW_OK ? run_steps(work) : result;
}

lbcase_new_rc lbcase_new_run(lbcase_new_work *work, const lbcase_def *def) {
    if (work == NULL || def == NULL || !core_buf_init(&work->text, work->text_room, sizeof work->text_room)) {
        return LBCASE_NEW_ARG;
    }
    if (!lbcase_case_text(def, &work->text)) {
        return LBCASE_NEW_TEXT;
    }
    return lbcase_new_run_text(work, def->seed, core_buf_str(&work->text));
}

lbcase_block lbcase_new_block(const lbcase_new_work *work) {
    return (lbcase_block){core_buf_str(&work->transcript), {work->dump_room, work->dump_length}};
}

const char *lbcase_new_rc_text(lbcase_new_rc result) {
    static const char *const texts[] = {"ok", "bad argument", "the case text is not a case", "the files did not open",
                                        "the seed log was refused", "the new runner stopped", "the new dump failed"};
    return (size_t)result < sizeof texts / sizeof texts[0] ? texts[result] : "unknown";
}
