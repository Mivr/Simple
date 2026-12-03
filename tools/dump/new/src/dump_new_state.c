#include <string.h>

#include "tools/dump/new/dump_new.h"

const void *dump_new_state_of(dump_new_writer *writer, const char *selector, uint32_t bytes) {
    uint32_t found = 0;
    if (writer->failure != DUMP_NEW_OK) return NULL;
    for (uint16_t system = 0; system < evplan_system_count(&writer->replay->plan); system++) {
        uint16_t index = evreplay_selector(writer->replay, system, selector);
        const void *state;
        if (index == EVPLAN_NONE) continue;
        state = evreplay_state(writer->replay, system, index, &found);
        if (state != NULL && found == bytes) return state;
        break;
    }
    dump_new_fail(writer, DUMP_NEW_SELECTOR);
    return NULL;
}
