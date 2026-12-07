#include <string.h>

#include "systems/outside/d1/d1_parse/src/d1_parse_glue.h"

void d1_parse_brands_from(const d1_brands_set *event, ev_bytes rows, d1_parse_brands *brands) {
    uint32_t held = rows.bytes == NULL ? 0u : rows.len / (uint32_t)sizeof(d1_parse_brand);
    uint32_t count = event->count < D1_PARSE_BRANDS_MAX ? event->count : (uint32_t)D1_PARSE_BRANDS_MAX;
    memset(brands, 0, sizeof *brands);
    if (count > held) count = held;
    if (count > 0) memcpy(brands->brand, rows.bytes, (size_t)count * sizeof(d1_parse_brand));
    brands->count = (uint8_t)count;
}

void d1_parse_brands_on_brands_set(d1_parse_brands *state, const ev_head *head, const d1_brands_set *event, ev_bytes tail) {
    (void)head;
    d1_parse_brands_from(event, tail, state);
}
