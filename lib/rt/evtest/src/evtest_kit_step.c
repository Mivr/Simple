#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/src/evtest_kit_internal.h"

static bool is_input(const evtest_kit *kit, uint16_t kind) {
    if (kit->extra.inputs == NULL) return false;
    for (uint16_t index = 0; index < kit->extra.input_count; index++) {
        if (kit->extra.inputs[index].kind == kind) return true;
    }
    return false;
}

evtest_rc evtest_kit_step_ready(const evtest_kit *kit, const evtest_event *event) {
    if (!evtest_outside_area(&kit->bench, event) || !evtest_seq_has_room(&kit->bench)) return EVTEST_ARG;
    if (evtest_journal_room(kit) < evplan_step_bytes(&kit->bench.plan, EVTEST_SYSTEM)) return EVTEST_MEMORY;
    return EVTEST_OK;
}

static evtest_rc step_checks(const evtest_kit *kit, const evtest_event *event) {
    evtest_rc checked = evtest_check_event(&kit->bench, event);
    if (checked != EVTEST_OK) return checked;
    if (!is_input(kit, event->kind)) return EVTEST_NOT_HANDLED;
    return evtest_kit_step_ready(kit, event);
}

static evstep_rc run(const evtest_kit *kit, const evtest_event *event, evstep_result *result) {
    static const unsigned char none[EV_ALIGN] = {0};
    const evtest *bench = &kit->bench;
    evstep_engine engine = {.plan = &bench->plan, .scratch = bench->config.scratch,
                            .scratch_bytes = bench->config.scratch_bytes, .check_states = true,
                            .blobs = kit->extra.blobs, .blob_context = kit->extra.blob_context};
    evstep_input input = {.system = EVTEST_SYSTEM, .stored = event->stored, .origin = NULL,
                          .head = evtest_head_of(event, bench->next_seq),
                          .payload = event->payload == NULL ? none : event->payload};
    evstep_area area = {.bytes = bench->config.area, .used = 0, .cap = bench->config.area_bytes};
    memset(result, 0, sizeof *result);
    return evstep_run(&engine, &input, &area, result);
}

static evtest_rc failed(evstep_rc stepped) {
    if (stepped == EVSTEP_NO_ROOM) return EVTEST_MEMORY;
    if (stepped == EVSTEP_INVALID) return EVTEST_INVALID;
    return stepped == EVSTEP_NOT_INPUT ? EVTEST_NOT_HANDLED : EVTEST_ARG;
}

static bool note_step(evtest_kit *kit, uint32_t bytes, bool stored) {
    rawfile_record record;
    uint32_t offset = 0;
    while (offset < bytes) {
        bool input = offset == 0;
        evtest_journal_head entry;
        if (!evtest_next_record(kit->bench.config.area, bytes, &offset, &record)) return false;
        entry = evtest_record_entry(&record.head, input && stored);
        if (!evtest_journal_add(kit, &entry, record.payload)) return false;
    }
    return true;
}

static void keep_outputs(evtest *bench, const evstep_result *result) {
    rawfile_record input;
    uint32_t input_bytes = 0;
    if (!evtest_next_record(bench->config.area, result->bytes, &input_bytes, &input)) input_bytes = result->bytes;
    memmove(bench->config.area, bench->config.area + input_bytes, result->bytes - input_bytes);
    memset(bench->config.area + (result->bytes - input_bytes), 0, input_bytes);
    bench->outputs = result->records > 0 ? result->records - 1u : 0;
    bench->output_bytes = result->bytes - input_bytes;
}

static bool recover_step(evtest_kit *kit, uint32_t bytes, bool stored) {
    rawfile_record input;
    rawfile_record refusal;
    ev_step_refused refused;
    uint32_t offset = 0;
    if (!evtest_next_record(kit->bench.config.area, bytes, &offset, &input)) return false;
    if (!evtest_next_record(kit->bench.config.area, bytes, &offset, &refusal)) return false;
    if (refusal.head.kind != EV_KIND_STEP_REFUSED || refusal.head.len != sizeof refused) return false;
    memcpy(&refused, refusal.payload, sizeof refused);
    evtest_kit_note_refusal(kit, &refused);
    kit->bench.refusal = kit->refusal.reason;
    evtest_kit_recover(kit);
    if (kit->spoiled) return true;
    if (!evtest_kit_take(kit, &input.head, input.payload, stored)) return false;
    return evtest_kit_take(kit, &refusal.head, refusal.payload, false);
}

static evtest_rc finished(evtest_kit *kit, evstep_rc stepped, const evstep_result *result, bool stored) {
    bool kept;
    kit->bench.next_seq = result->next_seq;
    if (stepped == EVSTEP_DONE) kept = note_step(kit, result->bytes, stored);
    else kept = recover_step(kit, result->bytes, stored);
    if (!kept) kit->spoiled = true;
    keep_outputs(&kit->bench, result);
    return stepped == EVSTEP_DONE ? EVTEST_OK : EVTEST_REFUSED;
}

static evtest_rc step_plain(evtest_kit *kit, const evtest_event *event) {
    evstep_result result;
    evstep_rc stepped;
    evtest_drop_outputs(&kit->bench);
    evtest_kit_forget_delivery(kit);
    stepped = run(kit, event, &result);
    if (stepped != EVSTEP_DONE && stepped != EVSTEP_REFUSED) return failed(stepped);
    return finished(kit, stepped, &result, event->stored);
}

evtest_rc evtest_kit_step_run(evtest_kit *kit, const evtest_event *event) {
    evtest_need_before before;
    evtest_rc ran;
    if (kit->bench.need.need == NULL) return step_plain(kit, event);
    evtest_need_begin(kit, event, &before);
    ran = step_plain(kit, event);
    if (ran != EVTEST_OK && ran != EVTEST_REFUSED) return ran;
    return evtest_need_end(kit, event, &before, ran);
}

evtest_rc evtest_kit_step(evtest_kit *kit, const evtest_event *event) {
    evtest_rc checked;
    if (!evtest_kit_usable(kit)) return EVTEST_ARG;
    kit->refusal = evtest_no_refusal();
    checked = step_checks(kit, event);
    if (checked != EVTEST_OK) return checked;
    return evtest_kit_step_run(kit, event);
}
