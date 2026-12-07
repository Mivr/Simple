#include <string.h>

#include "lib/fmt/cred/src/cred_index.h"
#include "lib/fmt/cred/src/cred_internal.h"

typedef struct cred_search_state {
    cred_window stored;
    cred_window decoded;
    cred_unit unit;
    uint64_t compared;
    bool escaped;
    bool found;
} cred_search_state;

bool cred_index_sound(const cred_index *table) {
    return table->mixed <= CRED_INDEX_WINDOWS && table->digits <= CRED_INDEX_WINDOWS - table->mixed;
}

static void store(cred_index *table, const cred_window *window) {
    if (window->region == CRED_REGION_NONE) {
        return;
    }
    if ((uint64_t)table->mixed + table->digits >= CRED_INDEX_WINDOWS) {
        table->state = CRED_INDEX_FAILED;
        return;
    }
    if (window->region == CRED_REGION_MIXED) {
        table->windows[table->mixed] = window->key;
        table->mixed++;
        return;
    }
    table->windows[CRED_INDEX_WINDOWS - 1 - table->digits] = window->key;
    table->digits++;
}

void cred_index_add(cred_index *table, core_str_t value) {
    cred_window window;
    if (table == NULL) {
        return;
    }
    if (table->state != CRED_INDEX_OPEN || !cred_index_sound(table) || (value.ptr == NULL && value.len > 0)) {
        table->state = CRED_INDEX_FAILED;
        return;
    }
    memset(&window, 0, sizeof window);
    for (uint64_t offset = 0; offset < value.len && table->state == CRED_INDEX_OPEN; offset++) {
        cred_window_push(&window, (unsigned char)value.ptr[offset]);
        store(table, &window);
    }
    cred_wipe(&window, sizeof window);
}

static uint64_t order_digits(cred_index *table) {
    uint64_t compared = 0;
    uint64_t *region = table->windows + CRED_INDEX_WINDOWS - table->digits;
    uint64_t kept;
    compared += cred_heap_sort(region, table->digits);
    kept = cred_keys_unique(region, table->digits, &compared);
    if (kept > 0 && kept < table->digits) {
        memmove(table->windows + CRED_INDEX_WINDOWS - kept, region, kept * sizeof region[0]);
        cred_wipe(region, (table->digits - kept) * sizeof region[0]);
    }
    table->digits = (uint32_t)kept;
    return compared;
}

uint64_t cred_index_order(cred_index *table) {
    uint64_t compared = cred_heap_sort(table->windows, table->mixed);
    table->mixed = (uint32_t)cred_keys_unique(table->windows, table->mixed, &compared);
    return compared + order_digits(table);
}

void cred_index_seal(cred_index *table) {
    if (table == NULL || table->state != CRED_INDEX_OPEN) {
        return;
    }
    if (!cred_index_sound(table)) {
        table->state = CRED_INDEX_FAILED;
        return;
    }
    (void)cred_index_order(table);
    table->state = CRED_INDEX_SEALED;
}

static bool lookup(const cred_index *table, const cred_window *window, uint64_t *compared) {
    const uint64_t *keys = table->windows;
    uint64_t low = 0;
    uint64_t high = window->region == CRED_REGION_MIXED ? table->mixed : 0;
    if (window->region == CRED_REGION_DIGITS) {
        keys = table->windows + CRED_INDEX_WINDOWS - table->digits;
        high = table->digits;
    }
    while (low < high) {
        uint64_t middle = low + ((high - low) >> 1);
        *compared += 1;
        if (keys[middle] == window->key) {
            return true;
        }
        low = keys[middle] < window->key ? middle + 1 : low;
        high = keys[middle] < window->key ? high : middle;
    }
    return false;
}

static uint64_t search_unit(const cred_index *table, core_str_t text, uint64_t offset, cred_search_state *state) {
    uint64_t used = cred_unit_read(text, offset, &state->unit);
    for (uint64_t index = 0; index < used && !state->found; index++) {
        cred_window_push(&state->stored, (unsigned char)text.ptr[offset + index]);
        state->found = lookup(table, &state->stored, &state->compared);
    }
    state->escaped = state->escaped || text.ptr[offset] == '\\';
    for (uint8_t index = 0; index < state->unit.count && !state->found; index++) {
        cred_window_push(&state->decoded, state->unit.bytes[index]);
        state->found = state->escaped && lookup(table, &state->decoded, &state->compared);
    }
    return used;
}

uint64_t cred_index_search(const cred_index *table, core_str_t text, bool *found) {
    cred_search_state state;
    uint64_t offset = 0;
    uint64_t compared;
    memset(&state, 0, sizeof state);
    while (offset < text.len && !state.found) {
        offset += search_unit(table, text, offset, &state);
    }
    *found = state.found;
    compared = state.compared;
    cred_wipe(&state, sizeof state);
    return compared;
}

static bool index_usable(const cred_index *table) {
    return table != NULL && table->state == CRED_INDEX_SEALED && cred_index_sound(table);
}

bool cred_index_finds(const cred_index *table, core_str_t text) {
    bool found = true;
    if (!index_usable(table) || (text.ptr == NULL && text.len > 0)) {
        return true;
    }
    if (text.len == 0 || (uint64_t)table->mixed + table->digits == 0) {
        return false;
    }
    (void)cred_index_search(table, text, &found);
    return found;
}

void cred_index_wipe(cred_index *table) {
    if (table != NULL) {
        cred_wipe(table, sizeof *table);
    }
}
