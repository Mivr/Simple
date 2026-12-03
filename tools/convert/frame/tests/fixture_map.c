#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/frame/tests/fixture_map.h"

static fixture_note note_of(const convert_old *record) {
    fixture_old_note old;
    fixture_note note;
    memcpy(&old, record->payload, sizeof old);
    note.key = old.key;
    note.amount = old.amount;
    note.mark = old.mark;
    return note;
}

static int64_t when_of(const convert_old *record) {
    fixture_old_note old;
    memcpy(&old, record->payload, sizeof old);
    return old.when;
}

static convert_rc emit_note(fixture_map_state *state, convert *frame, const fixture_note *note, convert_event *event) {
    ev_head written;
    convert_rc result;
    event->len = state->short_payload ? (uint32_t)sizeof note->key : (uint32_t)sizeof *note;
    event->payload = (const unsigned char *)note;
    result = convert_emit(frame, event, &written);
    if (result == CONVERT_OK && event->system == EAST) state->last_note_time = written.time_us;
    return state->ignore_failures ? CONVERT_OK : result;
}

static convert_event event_for(uint16_t type, const convert_old *record) {
    convert_event event = {EAST, LEDGER_NOTED, 0, NULL, CONVERT_TIME_RULES, 0};
    if (type == OLD_STAMPED) {
        event.time = CONVERT_TIME_WHEN;
        event.when = when_of(record);
    }
    if (type == OLD_POST) {
        event.system = WEST;
        event.kind = BOARD_POSTED;
    }
    return event;
}

static convert_rc hold(fixture_map_state *state, convert *frame, const fixture_note *note) {
    convert_event event = {EAST, LEDGER_NOTED, 0, NULL, CONVERT_TIME_RULES, 0};
    fixture_note pending = state->pending;
    bool was_held = state->held;
    state->held = true;
    state->pending = *note;
    if (!was_held) return CONVERT_OK;
    return emit_note(state, frame, &pending, &event);
}

static convert_rc map_record(void *context, const convert_old *record, convert *frame) {
    fixture_map_state *state = context;
    fixture_note note = note_of(record);
    convert_event event = event_for(record->type, record);
    state->records++;
    if (record->version != OLD_FIXTURE_VERSION) return CONVERT_UNMAPPED;
    if (record->type == OLD_HELD) return hold(state, frame, &note);
    if (state->emit_outside_scope) event.kind = EV_KIND_STARTED;
    return emit_note(state, frame, &note, &event);
}

static convert_rc map_flush(void *context, convert *frame) {
    fixture_map_state *state = context;
    convert_event event = {EAST, LEDGER_NOTED, 0, NULL, CONVERT_TIME_RULES, 0};
    fixture_note note = state->pending;
    state->flushes++;
    if (!state->held) return CONVERT_OK;
    state->held = false;
    return emit_note(state, frame, &note, &event);
}

static convert_rc map_after(void *context, const evreplay *replay, convert *frame) {
    fixture_map_state *state = context;
    uint32_t bytes = 0;
    uint16_t selector = evreplay_selector(replay, EAST, "ledger.book");
    const fixture_book *book = evreplay_state(replay, EAST, selector, &bytes);
    fixture_figure figure = {0, 0};
    convert_event event = {EAST, LEDGER_FIGURE, sizeof figure, NULL, CONVERT_TIME_EXACT, state->last_note_time};
    state->afters++;
    if (!state->figures) return CONVERT_OK;
    if (book == NULL || bytes != sizeof *book) return CONVERT_MAPPING;
    state->seen_noted = book->noted;
    state->seen_total = book->total;
    figure.count = book->noted;
    figure.total = book->total;
    event.payload = (const unsigned char *)&figure;
    return convert_emit(frame, &event, NULL);
}

static bool claims_fixture(uint16_t type) {
    return type == OLD_NOTE || type == OLD_STAMPED || type == OLD_HELD || type == OLD_POST;
}

static bool claims_post(uint16_t type) {
    return type == OLD_POST;
}

static bool claims_called(uint16_t type) {
    return type == CONVERT_OLD_CALLED;
}

static bool claims_all_but_called(uint16_t type) {
    return type != CONVERT_OLD_CALLED;
}

static convert_rc map_any(void *context, const convert_old *record, convert *frame) {
    fixture_map_state *state = context;
    fixture_note note = note_of(record);
    convert_event event = event_for(record->type % 2u == 0 ? OLD_NOTE : OLD_POST, record);
    state->records++;
    return emit_note(state, frame, &note, &event);
}

convert_mapping fixture_mapping(fixture_map_state *state) {
    convert_mapping mapping = {claims_fixture, map_record, map_flush, map_after, state};
    return mapping;
}

convert_mapping fixture_rival_mapping(void) {
    convert_mapping mapping = {claims_post, map_record, NULL, NULL, NULL};
    return mapping;
}

convert_mapping fixture_greedy_mapping(void) {
    convert_mapping mapping = {claims_called, map_record, NULL, NULL, NULL};
    return mapping;
}

convert_mapping fixture_everything_mapping(fixture_map_state *state) {
    convert_mapping mapping = {claims_all_but_called, map_any, map_flush, map_after, state};
    return mapping;
}
