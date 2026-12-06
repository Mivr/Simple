#include "tools/parity/cases/feedback/fbcase_old.h"

static fbcase_old_rc read_case(fbcase_old_work *work, core_str_t text) {
    core_buf_t why;
    if (!core_buf_init(&why, work->why_room, sizeof work->why_room)) {
        return FBCASE_OLD_ARG;
    }
    return case_read(&work->file, text, &why) == CASE_OK ? FBCASE_OLD_OK : FBCASE_OLD_TEXT;
}

static fbcase_old_rc open_files(fbcase_old_work *work, core_str_t log) {
    golden_old_work *golden = &work->golden;
    if (!simfs_init(&golden->files, golden->storage, sizeof golden->storage, GOLDEN_OLD_FILES, GOLDEN_OLD_DATA_BYTES)) {
        return FBCASE_OLD_FILES;
    }
    if (log.len == 0) {
        return FBCASE_OLD_OK;
    }
    return golden_old_replace_log(golden, (const unsigned char *)log.ptr, log.len) == GOLDEN_OLD_OK ? FBCASE_OLD_OK : FBCASE_OLD_SEED;
}

static fbcase_old_rc run_steps(fbcase_old_work *work) {
    golden_old_work *golden = &work->golden;
    parity_old_prepare(&golden->runner, simfs_port(&golden->files), (parity_old_bodies){NULL, NULL});
    if (!core_buf_init(&work->transcript, work->transcript_room, sizeof work->transcript_room)) {
        return FBCASE_OLD_ARG;
    }
    if (parity_old_run(&golden->runner, &work->file, &work->transcript) != PARITY_OLD_OK) {
        return FBCASE_OLD_STOPPED;
    }
    golden->families = DUMP_OLD_VENUE;
    return golden_old_dump(golden) == GOLDEN_OLD_OK ? FBCASE_OLD_OK : FBCASE_OLD_DUMP;
}

fbcase_old_rc fbcase_old_run_log(fbcase_old_work *work, core_str_t log, core_str_t text) {
    fbcase_old_rc result = read_case(work, text);
    if (result == FBCASE_OLD_OK) {
        result = open_files(work, log);
    }
    return result == FBCASE_OLD_OK ? run_steps(work) : result;
}

fbcase_old_rc fbcase_old_run_text(fbcase_old_work *work, fbcase_seed seed, core_str_t text) {
    core_str_t log = {NULL, 0};
    fbcase_seed_log(seed, &log);
    return fbcase_old_run_log(work, log, text);
}

fbcase_old_rc fbcase_old_run(fbcase_old_work *work, const fbcase_def *def) {
    if (work == NULL || def == NULL || !core_buf_init(&work->text, work->text_room, sizeof work->text_room)) {
        return FBCASE_OLD_ARG;
    }
    if (!fbcase_case_text(def, &work->text)) {
        return FBCASE_OLD_TEXT;
    }
    return fbcase_old_run_text(work, def->seed, core_buf_str(&work->text));
}

fbcase_block fbcase_old_block(const fbcase_old_work *work) {
    return (fbcase_block){core_buf_str(&work->transcript), {work->golden.text, work->golden.length}};
}

const char *fbcase_old_rc_text(fbcase_old_rc result) {
    static const char *const texts[] = {"ok", "bad argument", "the case text is not a case", "the files did not open",
                                        "the seed log was refused", "the old runner stopped", "the old dump failed"};
    return (size_t)result < sizeof texts / sizeof texts[0] ? texts[result] : "unknown";
}
