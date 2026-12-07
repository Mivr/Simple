#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/blobs/src/blobs_internal.h"
#include "lib/drv/blobs/tests/fixture.h"

enum {
    ROW_BYTES = 5,
    PUSH_BYTES = 2,
    ROW_CHOICES = BLOBS_KINDS + 2,
    USED_MOST = 3 * BLOBS_KINDS,
    ONLY_FLAG = 0x01
};

typedef struct fuzz_match {
    uint8_t row;
    bool is_close;
} fuzz_match;

static const uint16_t POOL[] = {0, KIND_PART, KIND_CLOSE, KIND_STORED, OTHER_PART, EVHOST_NONE};
static const uint16_t SYSTEMS[] = {INK, PAD, EV_MAX_SYSTEMS};
static bool prepared;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint16_t pick(const uint16_t *choices, size_t count, uint8_t byte) {
    return choices[byte % count];
}

static size_t take_rows(const uint8_t *data, size_t size) {
    size_t offset = 1;
    fx_kind_count = (uint16_t)(data[0] % ROW_CHOICES);
    memset(fx_kinds, 0, sizeof fx_kinds);
    for (uint16_t index = 0; index < fx_kind_count && index < BLOBS_KINDS && offset + ROW_BYTES <= size; index++) {
        const uint8_t *bytes = data + offset;
        fx_kinds[index] = (blobs_kinds){.system = pick(SYSTEMS, sizeof SYSTEMS / sizeof SYSTEMS[0], bytes[0]),
                                        .part_kind = pick(POOL, sizeof POOL / sizeof POOL[0], bytes[1]),
                                        .close_kind = pick(POOL, sizeof POOL / sizeof POOL[0], bytes[2]),
                                        .stored_kind = pick(POOL, sizeof POOL / sizeof POOL[0], bytes[3]),
                                        .stored_only = (bytes[4] & ONLY_FLAG) != 0};
        offset += ROW_BYTES;
    }
    return offset;
}

static uint32_t kinds_used(uint16_t system, uint16_t *used) {
    uint32_t count = 0;
    for (uint16_t index = 0; index < fx_kind_count; index++) {
        const blobs_kinds *row = &fx_kinds[index];
        if (row->system != system) continue;
        used[count] = row->stored_kind;
        count++;
        if (row->stored_only) continue;
        used[count] = row->part_kind;
        used[count + 1u] = row->close_kind;
        count += 2u;
    }
    return count;
}

static bool all_apart(const uint16_t *used, uint32_t count) {
    for (uint32_t first = 0; first < count; first++) {
        for (uint32_t second = first + 1u; second < count; second++) {
            if (used[first] == used[second]) return false;
        }
    }
    return true;
}

static bool model_valid(void) {
    uint16_t used[USED_MOST];
    uint32_t count;
    if (fx_kind_count == 0 || fx_kind_count > BLOBS_KINDS) return false;
    for (uint16_t index = 0; index < fx_kind_count; index++) {
        if (fx_kinds[index].system >= EV_MAX_SYSTEMS) return false;
    }
    count = kinds_used(INK, used);
    if (!all_apart(used, count)) return false;
    count = kinds_used(PAD, used);
    return all_apart(used, count);
}

static fuzz_match model_taking(uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < fx_kind_count; index++) {
        const blobs_kinds *row = &fx_kinds[index];
        bool writes = row->system == system && !row->stored_only;
        if (writes && row->part_kind == kind) return (fuzz_match){.row = (uint8_t)index, .is_close = false};
        if (writes && row->close_kind == kind) return (fuzz_match){.row = (uint8_t)index, .is_close = true};
    }
    return (fuzz_match){.row = BLOBS_NO_ROW, .is_close = false};
}

static uint8_t model_storing(uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < fx_kind_count; index++) {
        if (fx_kinds[index].system == system && fx_kinds[index].stored_kind == kind) return (uint8_t)index;
    }
    return BLOBS_NO_ROW;
}

static void compare_push(bool valid, uint16_t system, uint16_t kind) {
    bool is_close = false;
    fuzz_match want = valid ? model_taking(system, kind) : (fuzz_match){.row = BLOBS_NO_ROW, .is_close = false};
    uint8_t stored = valid ? model_storing(system, kind) : BLOBS_NO_ROW;
    uint8_t row = blobs_row_taking(&fx_store, system, kind, &is_close);
    require(row == want.row);
    require(row == BLOBS_NO_ROW || is_close == want.is_close);
    require(blobs_row_storing(&fx_store, system, kind) == stored);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    blobs_config config;
    bool valid;
    size_t offset;
    if (size == 0) return 0;
    if (!prepared) fx_reset();
    prepared = true;
    offset = take_rows(data, size);
    valid = model_valid();
    config = blobs_fx_config();
    require(blobs_init(&fx_store, &config) == valid);
    for (; offset + PUSH_BYTES <= size; offset += PUSH_BYTES) {
        compare_push(valid, (uint16_t)(data[offset] % 2u), pick(POOL, sizeof POOL / sizeof POOL[0], data[offset + 1u]));
    }
    return 0;
}
