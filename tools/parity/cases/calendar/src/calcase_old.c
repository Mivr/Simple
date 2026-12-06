#include "tools/parity/cases/calendar/calcase_old.h"


static calcase_old_rc read_case(calcase_old_work *work, const calcase_case_def *def) {
    core_buf_t why;
    if (!core_buf_init(&work->text, work->text_room, sizeof work->text_room) ||
        !core_buf_init(&why, work->why_room, sizeof work->why_room)) {
        return CALCASE_OLD_ARG;
    }
    if (!calcase_case_text(def, &work->text)) {
        return CALCASE_OLD_TEXT;
    }
    return case_read(&work->file, core_buf_str(&work->text), &why) == CASE_OK ? CALCASE_OLD_OK : CALCASE_OLD_TEXT;
}

static calcase_old_rc open_files(calcase_old_work *work, const calcase_case_def *def) {
    golden_old_work *golden = &work->golden;
    core_str_t log;
    if (!simfs_init(&golden->files, golden->storage, sizeof golden->storage, GOLDEN_OLD_FILES, GOLDEN_OLD_DATA_BYTES)) {
        return CALCASE_OLD_FILES;
    }
    if (!calcase_seed_log(def->seed, &log)) {
        return CALCASE_OLD_OK;
    }
    return golden_old_replace_log(golden, (const unsigned char *)log.ptr, log.len) == GOLDEN_OLD_OK ? CALCASE_OLD_OK : CALCASE_OLD_SEED;
}

static calcase_old_rc run_steps(calcase_old_work *work) {
    golden_old_work *golden = &work->golden;
    parity_old_prepare(&golden->runner, simfs_port(&golden->files), (parity_old_bodies){NULL, NULL});
    if (!core_buf_init(&work->transcript, work->transcript_room, sizeof work->transcript_room)) {
        return CALCASE_OLD_ARG;
    }
    if (parity_old_run(&golden->runner, &work->file, &work->transcript) != PARITY_OLD_OK) {
        return CALCASE_OLD_STOPPED;
    }
    return golden_old_dump(golden) == GOLDEN_OLD_OK ? CALCASE_OLD_OK : CALCASE_OLD_DUMP;
}

calcase_old_rc calcase_old_run(calcase_old_work *work, const calcase_case_def *def) {
    calcase_old_rc result;
    if (work == NULL || def == NULL) {
        return CALCASE_OLD_ARG;
    }
    result = read_case(work, def);
    if (result == CALCASE_OLD_OK) {
        result = open_files(work, def);
    }
    return result == CALCASE_OLD_OK ? run_steps(work) : result;
}

calcase_block calcase_old_block(const calcase_old_work *work) {
    return (calcase_block){core_buf_str(&work->transcript), {work->golden.text, work->golden.length}};
}

const char *calcase_old_rc_text(calcase_old_rc result) {
    static const char *const texts[] = {"ok", "bad argument", "the case text is not a case", "the files did not open",
                                        "the seed log was refused", "the old runner stopped", "the old dump failed"};
    return (size_t)result < sizeof texts / sizeof texts[0] ? texts[result] : "unknown";
}
