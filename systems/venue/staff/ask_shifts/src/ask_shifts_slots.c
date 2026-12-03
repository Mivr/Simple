#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/ask_shifts/src/ask_shifts_glue.h"

size_t ask_shifts_view(const ask_shifts_run *run, const shifts_event *event) {
    return shifts_view(run->state.roster, event, run->scratch->view, SHIFTS_PER_EVENT);
}

const shifts_shift *ask_shifts_find(const ask_shifts_run *run, size_t count, uint8_t position, uint8_t slot) {
    for (size_t index = 0; index < count && index < SHIFTS_PER_EVENT; index++) {
        const shifts_shift *shift = &run->scratch->view[index];
        if (shift->position == position && shift->slot == slot) return shift;
    }
    return NULL;
}

const shifts_shift *ask_shifts_held(const ask_shifts_run *run, size_t count, uint32_t person) {
    for (size_t index = 0; index < count && index < SHIFTS_PER_EVENT; index++) {
        if (run->scratch->view[index].person == person) return &run->scratch->view[index];
    }
    return NULL;
}

uint8_t ask_shifts_open_slot(const ask_shifts_run *run, size_t count, uint8_t position, bool highest) {
    uint8_t slot = 0;
    for (size_t index = 0; index < count && index < SHIFTS_PER_EVENT; index++) {
        const shifts_shift *shift = &run->scratch->view[index];
        if (shift->position != position || shift->person != 0u) continue;
        slot = shift->slot;
        if (!highest) break;
    }
    return slot;
}

void ask_shifts_no_open(const ask_shifts_run *run, uint8_t position) {
    core_buf_t *text = ask_shifts_failure(run);
    if (text == NULL) return;
    ask_shifts_put(text, "no open ");
    ask_shifts_put_position(run, text, position);
    ask_shifts_put(text, " shift on this event; give slot, or use add_shift");
}

void ask_shifts_twice(const ask_shifts_run *run, const shifts_shift *held, uint32_t person) {
    core_buf_t *text = ask_shifts_failure(run);
    if (text == NULL) return;
    ask_shifts_put(text, "Refused: ");
    ask_shifts_put_who(run, text, person);
    ask_shifts_put(text, " is already on ");
    ask_shifts_put_position(run, text, held->position);
    core_buf_put_char(text, ' ');
    core_buf_put_u64(text, held->slot);
    ask_shifts_put(text, " of this event.");
}
