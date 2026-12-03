#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/frame/src/convert_internal.h"

static evreplay_config replay_config(convert *frame, bool fold_only) {
    evreplay_config replay;
    memset(&replay, 0, sizeof replay);
    replay.application = frame->config.application;
    replay.files = frame->config.files;
    replay.file_name = convert_temporary(frame);
    replay.guard = &frame->replay_guard;
    replay.tables = frame->config.tables;
    replay.memory = frame->replay_memory;
    replay.memory_bytes = frame->replay_bytes;
    replay.scratch = frame->config.scratch;
    replay.scratch_bytes = frame->config.scratch_bytes;
    replay.group_bytes = frame->config.group_bytes;
    replay.window_bytes = frame->config.window_bytes;
    replay.fold_only = fold_only;
    return replay;
}

static evreplay_rc replay_file(convert *frame, bool fold_only) {
    evreplay_config replay = replay_config(frame, fold_only);
    evreplay_report report;
    frame->replay_guard.poisoned = false;
    frame->report.replay = evreplay_run(&frame->replay, &replay, &report);
    if (frame->report.replay == EVREPLAY_SAME && !fold_only && report.imported != frame->report.events +
                                                                                    frame->report.deliveries) {
        frame->report.replay = EVREPLAY_DIFFERENT;
    }
    return frame->report.replay;
}

static bool any_after(const convert *frame) {
    for (uint16_t index = 0; index < frame->config.mapping_count; index++) {
        if (frame->config.mappings[index].after != NULL) return true;
    }
    return false;
}

convert_rc convert_second_pass(convert *frame) {
    const convert_config *config = &frame->config;
    convert_rc result = CONVERT_OK;
    if (!any_after(frame)) return CONVERT_OK;
    if (replay_file(frame, true) != EVREPLAY_SAME) return convert_fail(frame, CONVERT_PASS);
    convert_begin_run(frame, 0, true);
    for (uint16_t index = 0; index < config->mapping_count && result == CONVERT_OK; index++) {
        const convert_mapping *mapping = &config->mappings[index];
        if (mapping->after == NULL) continue;
        result = mapping->after(mapping->context, &frame->replay, frame);
        if (frame->failure != CONVERT_OK) result = frame->failure;
        if (result != CONVERT_OK) return convert_fail(frame, result);
    }
    return convert_end_run(frame);
}

convert_rc convert_end_import(convert *frame) {
    unsigned char body[CONVERT_IMPORT_HEAD_BYTES + CONVERT_SEQ_BYTES * EV_MAX_SYSTEMS];
    uint16_t systems = frame->config.application->system_count;
    ev_bytes bytes = {body, (uint32_t)(CONVERT_IMPORT_HEAD_BYTES + CONVERT_SEQ_BYTES * systems), 0};
    uint32_t size;
    memset(body, 0, sizeof body);
    convert_store(body, systems, 2);
    convert_store(body + 2, CONVERT_IMPORT_ENDED, 2);
    for (uint16_t system = 0; system < systems; system++) {
        convert_store(body + CONVERT_IMPORT_HEAD_BYTES + CONVERT_SEQ_BYTES * system, frame->next_seq[system] - 1u, 8);
    }
    size = rawfile_put_body(frame->group, frame->area_bytes, RAWFILE_IMPORT, bytes);
    if (size == 0) return convert_fail(frame, CONVERT_FILE);
    frame->group_used = size;
    return convert_commit(frame);
}

convert_rc convert_verify(convert *frame) {
    if (replay_file(frame, false) != EVREPLAY_SAME) return convert_fail(frame, CONVERT_REPLAY);
    return CONVERT_OK;
}
