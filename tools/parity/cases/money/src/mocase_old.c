#include "tools/parity/cases/money/mocase_old.h"

static mocase_old_rc read_case(mocase_old_work *work, core_str_t text) {
    core_buf_t why;
    if (!core_buf_init(&why, work->why_room, sizeof work->why_room)) {
        return MOCASE_OLD_ARG;
    }
    return case_read(&work->file, text, &why) == CASE_OK ? MOCASE_OLD_OK : MOCASE_OLD_TEXT;
}

static mocase_old_rc open_files(mocase_old_work *work, core_str_t log) {
    golden_old_work *golden = &work->golden;
    if (!simfs_init(&golden->files, golden->storage, sizeof golden->storage, GOLDEN_OLD_FILES, GOLDEN_OLD_DATA_BYTES)) {
        return MOCASE_OLD_FILES;
    }
    if (log.len == 0) {
        return MOCASE_OLD_OK;
    }
    return golden_old_replace_log(golden, (const unsigned char *)log.ptr, log.len) == GOLDEN_OLD_OK ? MOCASE_OLD_OK : MOCASE_OLD_SEED;
}

static mocase_old_rc run_steps(mocase_old_work *work) {
    golden_old_work *golden = &work->golden;
    parity_old_prepare(&golden->runner, simfs_port(&golden->files), (parity_old_bodies){NULL, NULL});
    if (!core_buf_init(&work->transcript, work->transcript_room, sizeof work->transcript_room)) {
        return MOCASE_OLD_ARG;
    }
    if (parity_old_run(&golden->runner, &work->file, &work->transcript) != PARITY_OLD_OK) {
        return MOCASE_OLD_STOPPED;
    }
    golden->families = DUMP_OLD_VENUE | DUMP_OLD_NOTIFY | DUMP_OLD_MONEY;
    return golden_old_dump(golden) == GOLDEN_OLD_OK ? MOCASE_OLD_OK : MOCASE_OLD_DUMP;
}

mocase_old_rc mocase_old_run_log(mocase_old_work *work, core_str_t log, core_str_t text) {
    mocase_old_rc result = read_case(work, text);
    if (result == MOCASE_OLD_OK) {
        result = open_files(work, log);
    }
    return result == MOCASE_OLD_OK ? run_steps(work) : result;
}

mocase_old_rc mocase_old_run_text(mocase_old_work *work, mocase_seed seed, core_str_t text) {
    core_str_t log = {NULL, 0};
    mocase_seed_log(seed, &log);
    return mocase_old_run_log(work, log, text);
}

mocase_old_rc mocase_old_run(mocase_old_work *work, const mocase_def *def) {
    if (work == NULL || def == NULL || !core_buf_init(&work->text, work->text_room, sizeof work->text_room)) {
        return MOCASE_OLD_ARG;
    }
    if (!mocase_case_text(def, &work->text)) {
        return MOCASE_OLD_TEXT;
    }
    return mocase_old_run_text(work, def->seed, core_buf_str(&work->text));
}

mocase_block mocase_old_block(const mocase_old_work *work) {
    return (mocase_block){core_buf_str(&work->transcript), {work->golden.text, work->golden.length}};
}

const char *mocase_old_rc_text(mocase_old_rc result) {
    static const char *const texts[] = {"ok", "bad argument", "the case text is not a case", "the files did not open",
                                        "the seed log was refused", "the old runner stopped", "the old dump failed"};
    return (size_t)result < sizeof texts / sizeof texts[0] ? texts[result] : "unknown";
}
