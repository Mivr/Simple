#include "tools/parity/cases/labour/lbcase_old.h"

static lbcase_old_rc read_case(lbcase_old_work *work, core_str_t text) {
    core_buf_t why;
    if (!core_buf_init(&why, work->why_room, sizeof work->why_room)) {
        return LBCASE_OLD_ARG;
    }
    return case_read(&work->file, text, &why) == CASE_OK ? LBCASE_OLD_OK : LBCASE_OLD_TEXT;
}

static lbcase_old_rc open_files(lbcase_old_work *work, core_str_t log) {
    golden_old_work *golden = &work->golden;
    if (!simfs_init(&golden->files, golden->storage, sizeof golden->storage, GOLDEN_OLD_FILES, GOLDEN_OLD_DATA_BYTES)) {
        return LBCASE_OLD_FILES;
    }
    if (log.len == 0) {
        return LBCASE_OLD_OK;
    }
    return golden_old_replace_log(golden, (const unsigned char *)log.ptr, log.len) == GOLDEN_OLD_OK ? LBCASE_OLD_OK : LBCASE_OLD_SEED;
}

static lbcase_old_rc run_steps(lbcase_old_work *work) {
    golden_old_work *golden = &work->golden;
    parity_old_prepare(&golden->runner, simfs_port(&golden->files), (parity_old_bodies){NULL, NULL});
    if (!core_buf_init(&work->transcript, work->transcript_room, sizeof work->transcript_room)) {
        return LBCASE_OLD_ARG;
    }
    if (parity_old_run(&golden->runner, &work->file, &work->transcript) != PARITY_OLD_OK) {
        return LBCASE_OLD_STOPPED;
    }
    golden->families = DUMP_OLD_VENUE;
    return golden_old_dump(golden) == GOLDEN_OLD_OK ? LBCASE_OLD_OK : LBCASE_OLD_DUMP;
}

lbcase_old_rc lbcase_old_run_log(lbcase_old_work *work, core_str_t log, core_str_t text) {
    lbcase_old_rc result = read_case(work, text);
    if (result == LBCASE_OLD_OK) {
        result = open_files(work, log);
    }
    return result == LBCASE_OLD_OK ? run_steps(work) : result;
}

lbcase_old_rc lbcase_old_run_text(lbcase_old_work *work, lbcase_seed seed, core_str_t text) {
    core_str_t log = {NULL, 0};
    lbcase_seed_log(seed, &log);
    return lbcase_old_run_log(work, log, text);
}

lbcase_old_rc lbcase_old_run(lbcase_old_work *work, const lbcase_def *def) {
    if (work == NULL || def == NULL || !core_buf_init(&work->text, work->text_room, sizeof work->text_room)) {
        return LBCASE_OLD_ARG;
    }
    if (!lbcase_case_text(def, &work->text)) {
        return LBCASE_OLD_TEXT;
    }
    return lbcase_old_run_text(work, def->seed, core_buf_str(&work->text));
}

lbcase_block lbcase_old_block(const lbcase_old_work *work) {
    return (lbcase_block){core_buf_str(&work->transcript), {work->golden.text, work->golden.length}};
}

const char *lbcase_old_rc_text(lbcase_old_rc result) {
    static const char *const texts[] = {"ok", "bad argument", "the case text is not a case", "the files did not open",
                                        "the seed log was refused", "the old runner stopped", "the old dump failed"};
    return (size_t)result < sizeof texts / sizeof texts[0] ? texts[result] : "unknown";
}
