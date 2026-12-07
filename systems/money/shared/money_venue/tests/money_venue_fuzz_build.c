#include <string.h>

#include "systems/money/foreign/money_foreign.h"
#include "systems/money/shared/money_venue/tests/money_venue_fuzz.h"

static const int64_t extremes[16] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, 1796378400, 1796414400, 1796443200,
                                     1796464800, 1774774800, 1792922400, INT64_MAX - 1, INT64_MAX, 7200, 86399,
                                     3155760000};

int64_t money_venue_fuzz_extreme(uint8_t selector) {
    return extremes[selector % 16u];
}

static void event_identity(uint8_t identity[16], uint8_t selector) {
    if (selector == 255u) memset(identity, 0, 16);
    else money_venue_bench_id(identity, selector % 6u);
}

static uint32_t amount(const uint8_t *record, uint8_t declared, uint32_t cap, bool direct) {
    return direct ? record[5] % (cap + 1u) : declared;
}

static uint32_t build_calendar(uint16_t kind, const uint8_t *record, bool direct, unsigned char *payload) {
    calendar_event_set core = {.start_utc = money_venue_fuzz_extreme(record[2]), .end_utc = money_venue_fuzz_extreme(record[3]), .brand = record[4],
                               .extra_brands = record[5], .status = record[6], .kind = record[7]};
    calendar_put_name head = {.text_bytes = record[2] % 60u};
    calendar_put_event_series link;
    uint32_t present = amount(record, (uint8_t)head.text_bytes, 100, direct);
    event_identity(core.event_id, record[1]);
    memcpy(head.event_id, core.event_id, 16);
    memcpy(link.event_id, core.event_id, 16);
    money_venue_bench_series_id(link.series_id, record[2] % 5u);
    if (kind == MONEY_FOREIGN_CALENDAR_EVENT_SET) memcpy(payload, &core, sizeof core);
    if (kind == MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET) memcpy(payload, &link, sizeof link);
    if (kind == MONEY_FOREIGN_CALENDAR_EVENT_REMOVED) memcpy(payload, core.event_id, 16);
    if (kind == MONEY_FOREIGN_CALENDAR_EVENT_SET) return sizeof core;
    if (kind == MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET) return sizeof link;
    if (kind == MONEY_FOREIGN_CALENDAR_EVENT_REMOVED) return 16;
    memcpy(payload, &head, sizeof head);
    memset(payload + sizeof head, record[3], present);
    return (uint32_t)sizeof head + present;
}

static uint32_t person_of(uint8_t selector, uint32_t raw) {
    static const uint32_t edges[] = {0, 1, 2, 127, 128, 129, UINT32_MAX};
    if (selector % 3u == 0u) return raw % 7u;
    return selector % 3u == 1u ? edges[raw % 7u] : raw;
}

static uint32_t pack_tail(unsigned char *payload, uint32_t fixed, uint32_t count, uint8_t letter) {
    memset(payload + fixed, 'a' + letter % 3, count);
    return fixed + count;
}

static uint32_t build_texts(uint16_t kind, const uint8_t *record, bool direct, unsigned char *payload) {
    uint32_t person = person_of(record[1], (uint32_t)record[3] | (uint32_t)record[4] << 8);
    uint8_t first = record[2] % 70u;
    uint8_t second = record[6] % 70u;
    people_added added = {.person = person, .name_bytes = first, .email_bytes = second};
    people_named named = {.person = person, .name_bytes = first};
    people_email_set email = {.person = person, .email_bytes = first};
    uint32_t first_part = amount(record, first, 80, direct);
    uint32_t second_part = amount(record, second, 80, direct);
    if (kind == MONEY_FOREIGN_PEOPLE_NAMED) memcpy(payload, &named, sizeof named);
    if (kind == MONEY_FOREIGN_PEOPLE_NAMED) return pack_tail(payload, sizeof named, first_part, record[7]);
    if (kind == MONEY_FOREIGN_PEOPLE_EMAIL_SET) memcpy(payload, &email, sizeof email);
    if (kind == MONEY_FOREIGN_PEOPLE_EMAIL_SET) return pack_tail(payload, sizeof email, first_part, record[7]);
    memcpy(payload, &added, sizeof added);
    return pack_tail(payload, sizeof added, first_part + second_part, record[7]);
}

static uint32_t build_people(uint16_t kind, const uint8_t *record, bool direct, unsigned char *payload) {
    people_removed removed = {.person = person_of(record[1], (uint32_t)record[3] | (uint32_t)record[4] << 8)};
    if (kind != MONEY_FOREIGN_PEOPLE_REMOVED) return build_texts(kind, record, direct, payload);
    memcpy(payload, &removed, sizeof removed);
    return sizeof removed;
}

static uint32_t build_defaults(const uint8_t *record, bool direct, unsigned char *payload) {
    staff_defaults head = {.line_count = record[2] % 15u};
    money_venue_line lines[14];
    uint32_t present = direct ? record[5] % 14u : head.line_count;
    money_venue_bench_series_id(head.series, record[1] % 5u);
    for (unsigned index = 0; index < 14; index++) {
        lines[index] = (money_venue_line){.position = (uint8_t)(1 + (record[3] + index) % 4u),
                                          .count = (uint8_t)(record[4] % 3u == 0u ? record[4] : 1u + (record[4] + index) % 3u),
                                          .start_offset = (int16_t)(record[6] * 20 - 1500), .end_offset = (int16_t)(record[7] * 20 - 1500)};
    }
    memcpy(payload, &head, sizeof head);
    memcpy(payload + sizeof head, lines, present * sizeof lines[0]);
    return (uint32_t)sizeof head + present * (uint32_t)sizeof lines[0];
}

static uint32_t build_roster(uint16_t kind, const uint8_t *record, bool direct, unsigned char *payload) {
    staff_position position = {.position = record[1] % 36u, .pay_cents = (int32_t)(record[3] * 100) - 100};
    staff_shift_row row = {.position = record[2] % 5u, .slot = record[3] % 6u, .flags = record[4] % 16u, .person = record[5] % 4u,
                           .start_offset = (int16_t)(record[6] * 20 - 1500), .end_offset = (int16_t)(record[7] * 20 - 1500),
                           .pay_cents = (int32_t)(record[7] * 50) - 50};
    staff_row_drop drop = {.position = row.position, .slot = row.slot};
    staff_frozen frozen = {.start_utc = money_venue_fuzz_extreme(record[3]), .end_utc = money_venue_fuzz_extreme(record[4])};
    event_identity(row.event, record[1]);
    memcpy(drop.event, row.event, 16);
    memcpy(frozen.event, row.event, 16);
    money_venue_bench_series_id(frozen.series, record[2] % 5u);
    if (kind == MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET) return build_defaults(record, direct, payload);
    if (kind == MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET) memcpy(payload, &position, sizeof position);
    if (kind == MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET) memcpy(payload, &row, sizeof row);
    if (kind == MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED) memcpy(payload, &drop, sizeof drop);
    if (kind == MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN) memcpy(payload, &frozen, sizeof frozen);
    if (kind == MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET) return sizeof position;
    if (kind == MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET) return sizeof row;
    return kind == MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED ? sizeof drop : sizeof frozen;
}

static const uint16_t fuzz_kinds[BENCH_FACT_COUNT] = {
    MONEY_FOREIGN_CALENDAR_EVENT_SET, MONEY_FOREIGN_CALENDAR_EVENT_NAMED, MONEY_FOREIGN_CALENDAR_EVENT_SLUGGED,
    MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, MONEY_FOREIGN_PEOPLE_ADDED,
    MONEY_FOREIGN_PEOPLE_NAMED, MONEY_FOREIGN_PEOPLE_EMAIL_SET, MONEY_FOREIGN_PEOPLE_REMOVED,
    MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET,
    MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED, MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN};

fuzz_record money_venue_fuzz_build(const uint8_t *record, bool direct, unsigned char *payload) {
    fuzz_record built = {.kind = fuzz_kinds[record[0] % BENCH_FACT_COUNT]};
    if (record[0] % BENCH_FACT_COUNT < 5) built.length = build_calendar(built.kind, record, direct, payload);
    else if (record[0] % BENCH_FACT_COUNT < 9) built.length = build_people(built.kind, record, direct, payload);
    else built.length = build_roster(built.kind, record, direct, payload);
    return built;
}
