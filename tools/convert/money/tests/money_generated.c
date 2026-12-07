#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/money/old/old_money.h"
#include "tools/convert/money/tests/money_fuzz_gen.h"
#include "tools/convert/money/tests/money_generated.h"
#include "tools/convert/money/tests/money_oldlog.h"

enum {
    CHUNKS = 48,
    INPUT_BYTES = CHUNKS * FUZZ_CHUNK,
    SHAPED_KINDS = 9,
    SHAPED_MASK = 0x7F,
    HEADER_BYTES = 32,
    RECORD_BYTES = 104,
    PAYLOAD_AT = 24,
    VERSION_AT = 2,
    RECEIPT_NIGHT_AT = 4
};

const figures_pin pinned_figures = {10002796974637676901ull, 1510, FIGURE_LOGS, 1151, 175, 1107, 177};

static uint8_t input[INPUT_BYTES];
static uint64_t seed_state;

static uint8_t next_byte(void) {
    seed_state = seed_state * 6364136223846793005ull + 1442695040888963407ull;
    return (uint8_t)(seed_state >> 33);
}

void generated_log(uint64_t seed, bool every_kind) {
    seed_state = seed;
    for (uint32_t index = 0; index < INPUT_BYTES; index++) input[index] = next_byte();
    for (uint32_t chunk = 0; chunk < CHUNKS; chunk++) {
        uint8_t *bytes = input + chunk * FUZZ_CHUNK;
        bytes[0] = (uint8_t)(every_kind ? chunk % SHAPED_KINDS : bytes[0] % SHAPED_KINDS);
        bytes[1] &= SHAPED_MASK;
    }
    kit_log_reset();
    convert_money_fuzz_generate(input, sizeof input);
}

static bool night_of(const unsigned char *record, int32_t *night) {
    uint16_t type = (uint16_t)(record[0] | (record[1] << 8));
    uint32_t offset = type == OLD_SALES_RECEIPT_SET ? RECEIPT_NIGHT_AT : 0;
    if (record[VERSION_AT] != KIT_VERSION) return false;
    if (type != OLD_SALES_RECEIPT_SET && type != OLD_SALES_NIGHT_TOTALS_SET && type != OLD_SALES_NIGHT_TOTALS_DROPPED) return false;
    memcpy(night, record + PAYLOAD_AT + offset, sizeof *night);
    return true;
}

static uint32_t insert(int32_t *nights, uint32_t count, uint32_t capacity, int32_t night) {
    uint32_t place = 0;
    while (place < count && nights[place] < night) place++;
    if ((place < count && nights[place] == night) || count == capacity) return count;
    memmove(nights + place + 1, nights + place, (count - place) * sizeof *nights);
    nights[place] = night;
    return count + 1;
}

uint32_t generated_nights(int32_t *nights, uint32_t capacity) {
    uint64_t size = 0;
    const unsigned char *log = kit_log_bytes(&size);
    uint32_t count = 0;
    for (uint64_t offset = HEADER_BYTES; offset + RECORD_BYTES <= size; offset += RECORD_BYTES) {
        int32_t night = 0;
        if (night_of(log + offset, &night)) count = insert(nights, count, capacity, night);
    }
    return count;
}

static uint64_t mix(uint64_t digest, const void *bytes, size_t count) {
    const unsigned char *data = bytes;
    for (size_t index = 0; index < count; index++) digest = (digest ^ data[index]) * 1099511628211ull;
    return digest;
}

void figures_add(figures_pin *pin, const night_view *view) {
    if (pin->nights == 0) pin->digest = 14695981039346656037ull;
    pin->digest = mix(pin->digest, &view->night, sizeof view->night);
    pin->digest = mix(pin->digest, &view->source, sizeof view->source);
    pin->digest = mix(pin->digest, &view->final, sizeof view->final);
    pin->digest = mix(pin->digest, view->receipts, sizeof view->receipts);
    pin->digest = mix(pin->digest, view->cents, sizeof view->cents);
    pin->nights++;
    pin->from_receipts += view->source == 1u ? 1u : 0u;
    pin->from_totals += view->source == 2u ? 1u : 0u;
    pin->finals += view->final;
    for (uint32_t hour = 0; hour < NIGHT_HOURS; hour++) pin->busy_hours += view->receipts[hour] != 0 ? 1u : 0u;
}
