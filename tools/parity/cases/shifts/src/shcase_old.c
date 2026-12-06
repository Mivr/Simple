#include "tools/parity/cases/shifts/shcase_old.h"

static shcase_old_rc read_case(shcase_old_work *work, core_str_t text) {
    core_buf_t why;
    if (!core_buf_init(&why, work->why_room, sizeof work->why_room)) {
        return SHCASE_OLD_ARG;
    }
    return case_read(&work->file, text, &why) == CASE_OK ? SHCASE_OLD_OK : SHCASE_OLD_TEXT;
}

static shcase_old_rc open_files(shcase_old_work *work, core_str_t log) {
    golden_old_work *golden = &work->golden;
    if (!simfs_init(&golden->files, golden->storage, sizeof golden->storage, GOLDEN_OLD_FILES, GOLDEN_OLD_DATA_BYTES)) {
        return SHCASE_OLD_FILES;
    }
    if (log.len == 0) {
        return SHCASE_OLD_OK;
    }
    return golden_old_replace_log(golden, (const unsigned char *)log.ptr, log.len) == GOLDEN_OLD_OK ? SHCASE_OLD_OK : SHCASE_OLD_SEED;
}

static shcase_old_rc run_steps(shcase_old_work *work) {
    golden_old_work *golden = &work->golden;
    parity_old_prepare(&golden->runner, simfs_port(&golden->files), (parity_old_bodies){NULL, NULL});
    if (!core_buf_init(&work->transcript, work->transcript_room, sizeof work->transcript_room)) {
        return SHCASE_OLD_ARG;
    }
    if (parity_old_run(&golden->runner, &work->file, &work->transcript) != PARITY_OLD_OK) {
        return SHCASE_OLD_STOPPED;
    }
    golden->families = DUMP_OLD_VENUE;
    return golden_old_dump(golden) == GOLDEN_OLD_OK ? SHCASE_OLD_OK : SHCASE_OLD_DUMP;
}

shcase_old_rc shcase_old_run_log(shcase_old_work *work, core_str_t log, core_str_t text) {
    shcase_old_rc result = read_case(work, text);
    if (result == SHCASE_OLD_OK) {
        result = open_files(work, log);
    }
    return result == SHCASE_OLD_OK ? run_steps(work) : result;
}

shcase_old_rc shcase_old_run_text(shcase_old_work *work, shcase_seed seed, core_str_t text) {
    core_str_t log = {NULL, 0};
    shcase_seed_log(seed, &log);
    return shcase_old_run_log(work, log, text);
}

shcase_old_rc shcase_old_run(shcase_old_work *work, const shcase_def *def) {
    if (work == NULL || def == NULL || !core_buf_init(&work->text, work->text_room, sizeof work->text_room)) {
        return SHCASE_OLD_ARG;
    }
    if (!shcase_case_text(def, &work->text)) {
        return SHCASE_OLD_TEXT;
    }
    return shcase_old_run_text(work, def->seed, core_buf_str(&work->text));
}

shcase_block shcase_old_block(const shcase_old_work *work) {
    return (shcase_block){core_buf_str(&work->transcript), {work->golden.text, work->golden.length}};
}

const char *shcase_old_rc_text(shcase_old_rc result) {
    static const char *const texts[] = {"ok", "bad argument", "the case text is not a case", "the files did not open",
                                        "the seed log was refused", "the old runner stopped", "the old dump failed"};
    return (size_t)result < sizeof texts / sizeof texts[0] ? texts[result] : "unknown";
}
