#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/src/evtest_kit_internal.h"

static bool owns(const evplan_instance *instance, uint16_t selector) {
    if (instance->module == NULL || instance->state == NULL) return false;
    if (selector < instance->first_selector) return false;
    return selector - instance->first_selector < instance->module->selector_count;
}

static unsigned char *place_in(const evplan_instance *instance, uint16_t selector, uint32_t *bytes) {
    const ev_selector *declared = &instance->module->selectors[selector - instance->first_selector];
    if ((uint64_t)declared->offset + declared->bytes > instance->module->state_bytes) return NULL;
    *bytes = declared->bytes;
    return (unsigned char *)instance->state + declared->offset;
}

unsigned char *evtest_selector_place(const evtest *bench, uint16_t selector, uint32_t *bytes) {
    uint16_t count = evplan_instance_count(&bench->plan, EVTEST_SYSTEM);
    *bytes = 0;
    for (uint16_t number = 0; number < count; number++) {
        const evplan_instance *found = evplan_instance_at(&bench->plan, EVTEST_SYSTEM, number);
        if (found != NULL && owns(found, selector)) return place_in(found, selector, bytes);
    }
    return NULL;
}

bool evtest_next_record(const unsigned char *bytes, uint32_t end, uint32_t *offset, rawfile_record *record) {
    if (*offset >= end || !rawfile_parse(bytes + *offset, end - *offset, *offset, record)) return false;
    *offset += record->size;
    return true;
}
