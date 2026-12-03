#include "tools/parity/cases/reservations/rvcase_old.h"

static rvcase_old_rc read_case(rvcase_old_work *work, core_str_t text) {
    core_buf_t why;
    if (!core_buf_init(&why, work->why_room, sizeof work->why_room)) {
        return RVCASE_OLD_ARG;
    }
    return case_read(&work->file, text, &why) == CASE_OK ? RVCASE_OLD_OK : RVCASE_OLD_TEXT;
}

static rvcase_old_rc open_files(rvcase_old_work *work, rvcase_seed seed) {
    golden_old_work *golden = &work->golden;
    core_str_t log;
    if (!simfs_init(&golden->files, golden->storage, sizeof golden->storage, GOLDEN_OLD_FILES, GOLDEN_OLD_DATA_BYTES)) {
        return RVCASE_OLD_FILES;
    }
    if (!rvcase_seed_log(seed, &log)) {
        return RVCASE_OLD_OK;
    }
    return golden_old_replace_log(golden, (const unsigned char *)log.ptr, log.len) == GOLDEN_OLD_OK ? RVCASE_OLD_OK : RVCASE_OLD_SEED;
}

static rvcase_old_rc run_steps(rvcase_old_work *work) {
    golden_old_work *golden = &work->golden;
    parity_old_prepare(&golden->runner, simfs_port(&golden->files), (parity_old_bodies){NULL, NULL});
    if (!core_buf_init(&work->transcript, work->transcript_room, sizeof work->transcript_room)) {
        return RVCASE_OLD_ARG;
    }
    if (parity_old_run(&golden->runner, &work->file, &work->transcript) != PARITY_OLD_OK) {
        return RVCASE_OLD_STOPPED;
    }
    return golden_old_dump(golden) == GOLDEN_OLD_OK ? RVCASE_OLD_OK : RVCASE_OLD_DUMP;
}

rvcase_old_rc rvcase_old_run_text(rvcase_old_work *work, rvcase_seed seed, core_str_t text) {
    rvcase_old_rc result = read_case(work, text);
    if (result == RVCASE_OLD_OK) {
        result = open_files(work, seed);
    }
    return result == RVCASE_OLD_OK ? run_steps(work) : result;
}

rvcase_old_rc rvcase_old_run(rvcase_old_work *work, const rvcase_def *def) {
    if (work == NULL || def == NULL || !core_buf_init(&work->text, work->text_room, sizeof work->text_room)) {
        return RVCASE_OLD_ARG;
    }
    if (!rvcase_case_text(def, &work->text)) {
        return RVCASE_OLD_TEXT;
    }
    return rvcase_old_run_text(work, def->seed, core_buf_str(&work->text));
}

rvcase_block rvcase_old_block(const rvcase_old_work *work) {
    return (rvcase_block){core_buf_str(&work->transcript), {work->golden.text, work->golden.length}};
}

const char *rvcase_old_rc_text(rvcase_old_rc result) {
    static const char *const texts[] = {"ok", "bad argument", "the case text is not a case", "the files did not open",
                                        "the seed log was refused", "the old runner stopped", "the old dump failed"};
    return (size_t)result < sizeof texts / sizeof texts[0] ? texts[result] : "unknown";
}
