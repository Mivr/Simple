#include "tools/parity/cases/viva/vvcase_old.h"

static vvcase_old_rc read_case(vvcase_old_work *work, const vvcase_def *def) {
    core_buf_t why;
    if (!core_buf_init(&why, work->why_room, sizeof work->why_room)) return VVCASE_OLD_ARG;
    return case_read(&work->file, vvcase_text(def), &why) == CASE_OK ? VVCASE_OLD_OK : VVCASE_OLD_TEXT;
}

static vvcase_old_rc open_files(vvcase_old_work *work, const vvcase_def *def) {
    golden_old_work *golden = &work->golden;
    if (!simfs_init(&golden->files, golden->storage, sizeof golden->storage, GOLDEN_OLD_FILES, GOLDEN_OLD_DATA_BYTES)) {
        return VVCASE_OLD_FILES;
    }
    parity_old_prepare(&golden->runner, simfs_port(&golden->files), (parity_old_bodies){NULL, vvcase_body});
    if (!parity_outside_setup_venue(&work->setup, def->services, vvcase_venue())) return VVCASE_OLD_ARG;
    if (!core_buf_init(&work->exchanges, work->exchange_room, sizeof work->exchange_room)) return VVCASE_OLD_ARG;
    return parity_old_outside(&golden->runner, &work->setup, &work->exchanges) ? VVCASE_OLD_OK : VVCASE_OLD_ARG;
}

static vvcase_old_rc dump_all(vvcase_old_work *work) {
    golden_old_work *golden = &work->golden;
    golden->families = DUMP_OLD_VENUE | DUMP_OLD_NOTIFY | DUMP_OLD_MONEY;
    if (golden_old_dump(golden) != GOLDEN_OLD_OK) return VVCASE_OLD_DUMP;
    if (!core_buf_init(&work->dump, work->dump_room, sizeof work->dump_room)) return VVCASE_OLD_ARG;
    core_buf_put_str(&work->dump, (core_str_t){golden->text, golden->length});
    vvcase_put_exchanges(&work->dump, core_buf_str(&work->exchanges));
    return core_buf_overflow(&work->dump) || core_buf_overflow(&work->exchanges) ? VVCASE_OLD_DUMP : VVCASE_OLD_OK;
}

static vvcase_old_rc run_steps(vvcase_old_work *work) {
    if (!core_buf_init(&work->transcript, work->transcript_room, sizeof work->transcript_room)) return VVCASE_OLD_ARG;
    if (parity_old_run(&work->golden.runner, &work->file, &work->transcript) != PARITY_OLD_OK) {
        return VVCASE_OLD_STOPPED;
    }
    return dump_all(work);
}

vvcase_old_rc vvcase_old_run(vvcase_old_work *work, const vvcase_def *def) {
    vvcase_old_rc result;
    if (work == NULL || def == NULL) return VVCASE_OLD_ARG;
    result = read_case(work, def);
    if (result == VVCASE_OLD_OK) result = open_files(work, def);
    return result == VVCASE_OLD_OK ? run_steps(work) : result;
}

vvcase_block vvcase_old_block(const vvcase_old_work *work) {
    return (vvcase_block){core_buf_str(&work->transcript), core_buf_str(&work->dump)};
}

const char *vvcase_old_rc_text(vvcase_old_rc result) {
    static const char *const texts[] = {"ok", "bad argument", "the case text is not a case", "the files did not open",
                                        "the old runner stopped", "the old dump failed"};
    return (size_t)result < sizeof texts / sizeof texts[0] ? texts[result] : "unknown";
}
