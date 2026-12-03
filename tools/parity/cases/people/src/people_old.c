#include "tools/parity/cases/people/people_old.h"

#include "tools/dump/new/golden/seed_log.h"

static people_old_rc read_case(people_old_work *work, const people_case_def *def) {
    core_buf_t why;
    if (!core_buf_init(&work->text, work->text_room, sizeof work->text_room) ||
        !core_buf_init(&why, work->why_room, sizeof work->why_room)) {
        return PEOPLE_OLD_ARG;
    }
    if (!people_case_text(def, &work->text)) {
        return PEOPLE_OLD_TEXT;
    }
    return case_read(&work->file, core_buf_str(&work->text), &why) == CASE_OK ? PEOPLE_OLD_OK : PEOPLE_OLD_TEXT;
}

static people_old_rc open_files(people_old_work *work, const people_case_def *def) {
    golden_old_work *golden = &work->golden;
    if (!simfs_init(&golden->files, golden->storage, sizeof golden->storage, GOLDEN_OLD_FILES, GOLDEN_OLD_DATA_BYTES)) {
        return PEOPLE_OLD_FILES;
    }
    if (def->seed == PEOPLE_SEED_EMPTY) {
        return PEOPLE_OLD_OK;
    }
    return golden_old_replace_log(golden, golden_seed_log, golden_seed_log_len) == GOLDEN_OLD_OK ? PEOPLE_OLD_OK : PEOPLE_OLD_SEED;
}

static people_old_rc run_steps(people_old_work *work) {
    golden_old_work *golden = &work->golden;
    parity_old_prepare(&golden->runner, simfs_port(&golden->files), (parity_old_bodies){NULL, NULL});
    if (!core_buf_init(&work->transcript, work->transcript_room, sizeof work->transcript_room)) {
        return PEOPLE_OLD_ARG;
    }
    if (parity_old_run(&golden->runner, &work->file, &work->transcript) != PARITY_OLD_OK) {
        return PEOPLE_OLD_STOPPED;
    }
    return golden_old_dump(golden) == GOLDEN_OLD_OK ? PEOPLE_OLD_OK : PEOPLE_OLD_DUMP;
}

people_old_rc people_old_run(people_old_work *work, const people_case_def *def) {
    people_old_rc result;
    if (work == NULL || def == NULL) {
        return PEOPLE_OLD_ARG;
    }
    result = read_case(work, def);
    if (result == PEOPLE_OLD_OK) {
        result = open_files(work, def);
    }
    return result == PEOPLE_OLD_OK ? run_steps(work) : result;
}

people_block people_old_block(const people_old_work *work) {
    return (people_block){core_buf_str(&work->transcript), {work->golden.text, work->golden.length}};
}

const char *people_old_rc_text(people_old_rc result) {
    static const char *const texts[] = {"ok", "bad argument", "the case text is not a case", "the files did not open",
                                        "the seed log was refused", "the old runner stopped", "the old dump failed"};
    return (size_t)result < sizeof texts / sizeof texts[0] ? texts[result] : "unknown";
}
