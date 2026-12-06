#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/books/src/books_convert_internal.h"

enum { OWNER_NUMBER_BYTES = 4 };

static const char PART[] = "part";

bool books_convert_part_of(const convert_old *record, textparts_part_t *part, uint32_t *owner) {
    uint32_t value = 0;
    memcpy(part, record->payload, sizeof *part);
    if (!textparts_part_ok(part)) return false;
    if (!books_convert_zero(part->owner + OWNER_NUMBER_BYTES, TEXTPARTS_OWNER_BYTES - OWNER_NUMBER_BYTES)) return false;
    for (uint32_t index = 0; index < OWNER_NUMBER_BYTES; index++) value |= (uint32_t)part->owner[index] << (8u * index);
    *owner = value;
    return value != 0;
}

void books_convert_stage_open(books_convert_stage *stage, uint32_t owner, uint8_t field, uint16_t capacity) {
    memset(stage, 0, sizeof *stage);
    stage->owner = owner;
    stage->field = field;
    stage->open = 1;
    stage->capacity = capacity < BOOKS_CONVERT_TEXT_BYTES ? capacity : BOOKS_CONVERT_TEXT_BYTES;
}

bool books_convert_stage_owns(const books_convert_stage *stage, uint32_t owner, uint8_t field) {
    return stage->open != 0 && stage->owner == owner && stage->field == field;
}

bool books_convert_stage_repeats(const books_convert_stage *stage, const textparts_part_t *part) {
    const textparts_state_t *state = &stage->state;
    if (state->n_parts != part->n_parts || state->next_part != part->part + 1u || state->len < part->len) return false;
    return memcmp(stage->text + state->len - part->len, part->text, part->len) == 0;
}

convert_rc books_convert_stage_apply(books_convert_stage *stage, const textparts_part_t *part, convert *frame, uint16_t kind) {
    if (books_convert_stage_repeats(stage, part)) return CONVERT_OK;
    if (textparts_apply(&stage->state, stage->text, stage->capacity, part) == TEXTPARTS_REFUSED) {
        return books_convert_stop(frame, kind, PART, part->part);
    }
    return CONVERT_OK;
}

bool books_convert_stage_complete(const books_convert_stage *stage) {
    return stage->open != 0 && textparts_complete(&stage->state);
}
