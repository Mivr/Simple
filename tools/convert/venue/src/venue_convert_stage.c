#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/venue/src/venue_convert_internal.h"

typedef enum part_mode { MODE_NONE = 0, MODE_CONTINUE, MODE_START, MODE_PRIME } part_mode;

static bool continues(const venue_convert_stage *stage, const textparts_part_t *part, uint8_t owner_kind) {
    if (stage->owner_kind != owner_kind || stage->field != part->field || part->part == 0) return false;
    if (!venue_convert_same(stage->owner, part->owner)) return false;
    return stage->state.n_parts == part->n_parts && stage->state.next_part == part->part;
}

static bool prefix_bytes(core_str_t stored, uint8_t parts, size_t *bytes) {
    textparts_part_t made;
    *bytes = 0;
    for (uint8_t index = 0; index < parts; index++) {
        if (!textparts_make(stored, index, &made)) return false;
        *bytes += made.len;
    }
    return true;
}

static core_str_t stored_text(const venue_convert *venue, const uint8_t *owner, uint8_t field) {
    bool known = false;
    core_str_t held = venue_convert_hold_text(venue, owner, field, &known);
    if (known) return held;
    return venue_convert_pool_text(&venue->reservations.book, owner, field);
}

static part_mode mode_of(const venue_convert *venue, const textparts_part_t *part, uint8_t owner_kind, size_t *base) {
    core_str_t stored;
    *base = 0;
    if (continues(&venue->stage, part, owner_kind)) {
        *base = venue->stage.state.len;
        return MODE_CONTINUE;
    }
    if (part->part == 0) return MODE_START;
    if (owner_kind != RESV_OWNER_RECORD) return MODE_NONE;
    stored = stored_text(venue, part->owner, part->field);
    if (textparts_count(stored) != part->n_parts || !prefix_bytes(stored, part->part, base)) return MODE_NONE;
    return MODE_PRIME;
}

static void open_stage(venue_convert *venue, const textparts_part_t *part, uint8_t owner_kind, size_t base) {
    venue_convert_stage *stage = &venue->stage;
    core_str_t stored = base == 0 ? (core_str_t){NULL, 0} : stored_text(venue, part->owner, part->field);
    memset(stage, 0, sizeof *stage);
    memcpy(stage->owner, part->owner, sizeof stage->owner);
    stage->owner_kind = owner_kind;
    stage->field = part->field;
    if (base == 0 || base > stored.len || base > sizeof stage->text) return;
    memcpy(stage->text, stored.ptr, base);
    stage->state = (textparts_state_t){(uint16_t)base, part->part, part->n_parts};
}

static convert_rc deliver(venue_convert *venue, convert *frame) {
    venue_convert_stage *stage = &venue->stage;
    core_str_t text = {stage->text, stage->state.len};
    reservations_text_set event;
    if (venue_convert_hold_takes(venue, stage->owner, stage->owner_kind, text)) return CONVERT_OK;
    if (stage->owner_kind != RESV_OWNER_RECORD) return CONVERT_MAPPING;
    convert_rc result = venue_convert_flush(venue, frame);
    if (result != CONVERT_OK) return result;
    memset(&event, 0, sizeof event);
    memcpy(event.reservation, stage->owner, sizeof event.reservation);
    event.field = stage->field;
    event.text_bytes = stage->state.len;
    memcpy(venue->payload, &event, sizeof event);
    memcpy(venue->payload + sizeof event, stage->text, stage->state.len);
    return venue_convert_rules(venue, frame, RESERVATIONS_TEXT_SET, (uint32_t)sizeof event + event.text_bytes);
}

static bool part_of(const convert_old *record, textparts_part_t *part) {
    memcpy(part, record->payload, sizeof *part);
    return textparts_part_ok(part) && venue_convert_text_bit(part->field) != 0;
}

convert_rc venue_convert_part(venue_convert *venue, const convert_old *record, uint8_t owner_kind, convert *frame) {
    textparts_part_t part;
    textparts_rc_t applied;
    size_t base = 0;
    part_mode mode;
    convert_rc result;
    if (!part_of(record, &part)) return CONVERT_MAPPING;
    mode = mode_of(venue, &part, owner_kind, &base);
    if (mode == MODE_NONE) return CONVERT_MAPPING;
    if (mode != MODE_CONTINUE) open_stage(venue, &part, owner_kind, base);
    applied = textparts_apply(&venue->stage.state, venue->stage.text, venue_convert_text_max(part.field), &part);
    if (applied == TEXTPARTS_REFUSED) return CONVERT_MAPPING;
    if (applied == TEXTPARTS_MORE) return CONVERT_OK;
    result = deliver(venue, frame);
    memset(&venue->stage, 0, sizeof venue->stage);
    return result;
}
