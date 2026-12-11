#include "tools/parity/cases/bank/bkcase_old.h"

static bkcase_old_rc read_case(bkcase_old_work *work, core_str_t text) {
    core_buf_t why;
    if (!core_buf_init(&why, work->why_room, sizeof work->why_room)) {
        return BKCASE_OLD_ARG;
    }
    return case_read(&work->file, text, &why) == CASE_OK ? BKCASE_OLD_OK : BKCASE_OLD_TEXT;
}

static bkcase_old_rc open_files(bkcase_old_work *work, core_str_t log) {
    golden_old_work *golden = &work->golden;
    if (!simfs_init(&golden->files, golden->storage, sizeof golden->storage, GOLDEN_OLD_FILES, GOLDEN_OLD_DATA_BYTES)) {
        return BKCASE_OLD_FILES;
    }
    if (log.len == 0) {
        return BKCASE_OLD_OK;
    }
    return golden_old_replace_log(golden, (const unsigned char *)log.ptr, log.len) == GOLDEN_OLD_OK ? BKCASE_OLD_OK : BKCASE_OLD_SEED;
}

static bkcase_old_rc run_steps(bkcase_old_work *work) {
    golden_old_work *golden = &work->golden;
    parity_old_prepare(&golden->runner, simfs_port(&golden->files), (parity_old_bodies){NULL, NULL});
    if (!core_buf_init(&work->transcript, work->transcript_room, sizeof work->transcript_room)) {
        return BKCASE_OLD_ARG;
    }
    if (parity_old_run(&golden->runner, &work->file, &work->transcript) != PARITY_OLD_OK) {
        return BKCASE_OLD_STOPPED;
    }
    golden->families = DUMP_OLD_VENUE | DUMP_OLD_MONEY;
    return golden_old_dump(golden) == GOLDEN_OLD_OK ? BKCASE_OLD_OK : BKCASE_OLD_DUMP;
}

bkcase_old_rc bkcase_old_run_log(bkcase_old_work *work, core_str_t log, core_str_t text) {
    bkcase_old_rc result = read_case(work, text);
    if (result == BKCASE_OLD_OK) {
        result = open_files(work, log);
    }
    return result == BKCASE_OLD_OK ? run_steps(work) : result;
}

bkcase_old_rc bkcase_old_run_text(bkcase_old_work *work, bkcase_seed seed, core_str_t text) {
    core_str_t log = {NULL, 0};
    bkcase_seed_log(seed, &log);
    return bkcase_old_run_log(work, log, text);
}

bkcase_old_rc bkcase_old_run(bkcase_old_work *work, const bkcase_def *def) {
    if (work == NULL || def == NULL || !core_buf_init(&work->text, work->text_room, sizeof work->text_room)) {
        return BKCASE_OLD_ARG;
    }
    if (!bkcase_case_text(def, &work->text)) {
        return BKCASE_OLD_TEXT;
    }
    return bkcase_old_run_text(work, def->seed, core_buf_str(&work->text));
}

bkcase_block bkcase_old_block(const bkcase_old_work *work) {
    return (bkcase_block){core_buf_str(&work->transcript), {work->golden.text, work->golden.length}};
}

const char *bkcase_old_rc_text(bkcase_old_rc result) {
    static const char *const texts[] = {"ok", "bad argument", "the case text is not a case", "the files did not open",
                                        "the seed log was refused", "the old runner stopped", "the old dump failed"};
    return (size_t)result < sizeof texts / sizeof texts[0] ? texts[result] : "unknown";
}
