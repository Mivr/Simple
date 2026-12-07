#include "tools/parity/cases/notifications/ntcase_old.h"

static ntcase_old_rc read_case(ntcase_old_work *work, core_str_t text) {
    core_buf_t why;
    if (!core_buf_init(&why, work->why_room, sizeof work->why_room)) {
        return NTCASE_OLD_ARG;
    }
    return case_read(&work->file, text, &why) == CASE_OK ? NTCASE_OLD_OK : NTCASE_OLD_TEXT;
}

static ntcase_old_rc open_files(ntcase_old_work *work, core_str_t log) {
    golden_old_work *golden = &work->golden;
    if (!simfs_init(&golden->files, golden->storage, sizeof golden->storage, GOLDEN_OLD_FILES, GOLDEN_OLD_DATA_BYTES)) {
        return NTCASE_OLD_FILES;
    }
    if (log.len == 0) {
        return NTCASE_OLD_OK;
    }
    return golden_old_replace_log(golden, (const unsigned char *)log.ptr, log.len) == GOLDEN_OLD_OK ? NTCASE_OLD_OK : NTCASE_OLD_SEED;
}

static ntcase_old_rc run_steps(ntcase_old_work *work) {
    golden_old_work *golden = &work->golden;
    parity_old_prepare(&golden->runner, simfs_port(&golden->files), (parity_old_bodies){NULL, NULL});
    if (!core_buf_init(&work->transcript, work->transcript_room, sizeof work->transcript_room)) {
        return NTCASE_OLD_ARG;
    }
    if (parity_old_run(&golden->runner, &work->file, &work->transcript) != PARITY_OLD_OK) {
        return NTCASE_OLD_STOPPED;
    }
    golden->families = DUMP_OLD_VENUE | DUMP_OLD_NOTIFY;
    return golden_old_dump(golden) == GOLDEN_OLD_OK ? NTCASE_OLD_OK : NTCASE_OLD_DUMP;
}

ntcase_old_rc ntcase_old_run_log(ntcase_old_work *work, core_str_t log, core_str_t text) {
    ntcase_old_rc result = read_case(work, text);
    if (result == NTCASE_OLD_OK) {
        result = open_files(work, log);
    }
    return result == NTCASE_OLD_OK ? run_steps(work) : result;
}

ntcase_old_rc ntcase_old_run_text(ntcase_old_work *work, ntcase_seed seed, core_str_t text) {
    core_str_t log = {NULL, 0};
    ntcase_seed_log(seed, &log);
    return ntcase_old_run_log(work, log, text);
}

ntcase_old_rc ntcase_old_run(ntcase_old_work *work, const ntcase_def *def) {
    if (work == NULL || def == NULL || !core_buf_init(&work->text, work->text_room, sizeof work->text_room)) {
        return NTCASE_OLD_ARG;
    }
    if (!ntcase_case_text(def, &work->text)) {
        return NTCASE_OLD_TEXT;
    }
    return ntcase_old_run_text(work, def->seed, core_buf_str(&work->text));
}

ntcase_block ntcase_old_block(const ntcase_old_work *work) {
    return (ntcase_block){core_buf_str(&work->transcript), {work->golden.text, work->golden.length}};
}

const char *ntcase_old_rc_text(ntcase_old_rc result) {
    static const char *const texts[] = {"ok", "bad argument", "the case text is not a case", "the files did not open",
                                        "the seed log was refused", "the old runner stopped", "the old dump failed"};
    return (size_t)result < sizeof texts / sizeof texts[0] ? texts[result] : "unknown";
}
