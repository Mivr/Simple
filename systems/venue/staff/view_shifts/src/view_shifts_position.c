#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/view_shifts/src/view_shifts_glue.h"

void view_shifts_fill_list_positions(rows *builder, const void *subject) {
    const view_shifts_subject *view_subject = subject;
    uint64_t count = 0;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    for (uint8_t number = 1; number <= SHIFTS_POSITIONS_CAP; number++) {
        count += shifts_position_of(view_subject->roster, number) != NULL ? 1u : 0u;
    }
    words_put_count(builder, VIEW_SHIFTS_KEY_COUNT, count, &(words_noun){"position.", "positions."});
    rows_literal(builder, "\n");
    for (uint8_t number = 1; number <= SHIFTS_POSITIONS_CAP; number++) {
        const shifts_position *position = shifts_position_of(view_subject->roster, number);
        if (position != NULL) view_shifts_put_position(builder, position);
    }
}

static const char *view_shifts_position_head(const staff_answered_shifts *event) {
    if (event->outcome != STAFF_OUTCOME_CHANGED) return "Unchanged: position ";
    return event->holder != 0u ? "Added position " : "Changed position ";
}

void view_shifts_fill_set_position(rows *builder, const void *subject) {
    const view_shifts_subject *view_subject = subject;
    const staff_answered_shifts *event = view_subject->answered;
    const shifts_position *position = shifts_position_of(view_subject->roster, event->position);
    rows_begin(builder, VIEW_SHIFTS_SHAPE_HEAD);
    rows_literal(builder, view_shifts_position_head(event));
    view_shifts_put_field(builder, VIEW_SHIFTS_KEY_NAME, position->name, sizeof position->name);
    rows_literal(builder, " (id ");
    rows_unsigned(builder, VIEW_SHIFTS_KEY_NUMBER, position->number);
    rows_literal(builder, ").\n");
    view_shifts_put_position(builder, position);
    view_shifts_put_warning(builder, view_subject);
}
