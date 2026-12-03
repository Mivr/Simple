#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/frame/src/convert_internal.h"

static bool visit_created(void *context, const rawfile_record *record) {
    (void)context;
    return record != NULL;
}

static convert_rc create_file(convert *frame) {
    rawfile_open_args args;
    rawfile_opened opened;
    memset(&args, 0, sizeof args);
    args.files = frame->config.files;
    args.random = frame->config.random;
    args.name = convert_temporary(frame);
    args.guard = &frame->guard;
    args.group_max = frame->config.group_bytes;
    args.import = true;
    args.buffer = frame->group;
    args.buffer_bytes = frame->area_bytes;
    args.visit = visit_created;
    frame->report.file = rawfile_open(&frame->file, &args, &opened);
    memset(frame->group, 0, frame->area_bytes);
    if (frame->report.file != RAWFILE_OK) return convert_fail(frame, CONVERT_FILE);
    frame->report.groups = 1;
    return CONVERT_OK;
}

static convert_rc convert_records(convert *frame) {
    convert_old record;
    convert_rc result = CONVERT_OK;
    while (result == CONVERT_OK && frame->reader.index < frame->reader.count) {
        result = convert_old_next(frame, &record);
        if (result != CONVERT_OK) return convert_fail(frame, result);
        result = convert_record(frame, &record);
    }
    if (result == CONVERT_OK) result = convert_end_run(frame);
    return result;
}

static convert_rc write_file(convert *frame) {
    convert_rc result = create_file(frame);
    if (result == CONVERT_OK) result = convert_records(frame);
    if (result == CONVERT_OK) result = convert_second_pass(frame);
    if (result == CONVERT_OK) result = convert_end_import(frame);
    rawfile_close(&frame->file);
    return result;
}

static convert_rc move_file(convert *frame) {
    convert_rc result = convert_name_free(frame, frame->config.name);
    convert_mover mover = frame->config.mover;
    if (result != CONVERT_OK) return convert_fail(frame, result);
    if (mover.move(mover.context, convert_temporary(frame), frame->config.name) != PORTS_KFS_OK) {
        return convert_fail(frame, CONVERT_MOVE);
    }
    return CONVERT_OK;
}

static convert_rc prepare(convert *frame, const convert_config *config) {
    convert_rc result = convert_setup(frame, config);
    if (result == CONVERT_OK) result = convert_name_free(frame, config->name);
    if (result == CONVERT_OK) result = convert_old_scan(frame);
    if (result == CONVERT_OK) result = convert_name_pick(frame);
    return result;
}

convert_rc convert_run(convert *frame, const convert_config *config, convert_report *report) {
    convert_rc result;
    if (frame == NULL) return CONVERT_ARG;
    memset(frame, 0, sizeof *frame);
    result = prepare(frame, config);
    if (result == CONVERT_OK) result = write_file(frame);
    if (result == CONVERT_OK) result = convert_verify(frame);
    if (result == CONVERT_OK) result = move_file(frame);
    frame->report.result = result;
    if (report != NULL) *report = frame->report;
    return result;
}
