#include <string.h>

#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/shared/outside_venue/tests/outside_venue_fuzz.h"

static const int64_t extremes[16] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, 1796378400, 1796414400, 1796443200,
                                     1796464800, 1774774800, 1792922400, INT64_MAX - 1, INT64_MAX, 7200, 86399,
                                     3155760000};

static const uint32_t changes[8] = {0, 1, 2, 3, 4, 5, 0x7FFFFFFF, UINT32_MAX};

int64_t fuzz_extreme(uint8_t selector) {
    return extremes[selector % 16u];
}

static void event_identity(uint8_t identity[16], uint8_t selector) {
    if (selector == 255u) memset(identity, 0, 16);
    else outside_venue_bench_id(identity, selector % 6u);
}

static void resv_identity(uint8_t identity[16], uint8_t selector) {
    if (selector == 255u) memset(identity, 0, 16);
    else outside_venue_bench_resv_id(identity, selector % 5u);
}

static uint32_t amount(const uint8_t *record, uint32_t declared, uint32_t cap, bool direct) {
    return direct ? record[5] % (cap + 1u) : declared;
}

static uint32_t build_text(const uint8_t *record, bool direct, unsigned char *payload, bool series) {
    calendar_put_name head = {.text_bytes = record[2] % 60u};
    calendar_put_series named = {.name_bytes = head.text_bytes};
    uint32_t present = amount(record, head.text_bytes, 100, direct);
    event_identity(head.event_id, record[1]);
    outside_venue_bench_series_id(named.series_id, record[1] % 6u);
    if (series) memcpy(payload, &named, sizeof named);
    else memcpy(payload, &head, sizeof head);
    memset(payload + sizeof head, 'a' + record[3] % 3, present);
    return (uint32_t)sizeof head + present;
}

static uint32_t build_calendar(uint16_t kind, const uint8_t *record, bool direct, unsigned char *payload) {
    calendar_event_set core = {.start_utc = fuzz_extreme(record[2]), .end_utc = fuzz_extreme(record[3]), .brand = record[4],
                               .extra_brands = record[5], .status = record[6], .kind = record[7]};
    calendar_put_event_series link;
    event_identity(core.event_id, record[1]);
    memcpy(link.event_id, core.event_id, 16);
    outside_venue_bench_series_id(link.series_id, record[2] % 5u);
    if (kind == OUTSIDE_FOREIGN_CALENDAR_EVENT_SET) memcpy(payload, &core, sizeof core);
    if (kind == OUTSIDE_FOREIGN_CALENDAR_EVENT_SERIES_SET) memcpy(payload, &link, sizeof link);
    if (kind == OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED) memcpy(payload, core.event_id, 16);
    if (kind == OUTSIDE_FOREIGN_CALENDAR_SERIES_REMOVED) outside_venue_bench_series_id(payload, record[1] % 6u);
    if (kind == OUTSIDE_FOREIGN_CALENDAR_EVENT_SET) return sizeof core;
    if (kind == OUTSIDE_FOREIGN_CALENDAR_EVENT_SERIES_SET) return sizeof link;
    if (kind == OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED || kind == OUTSIDE_FOREIGN_CALENDAR_SERIES_REMOVED) return 16;
    return build_text(record, direct, payload, kind == OUTSIDE_FOREIGN_CALENDAR_SERIES_SET);
}

static uint32_t build_set(const uint8_t *record, unsigned char *payload) {
    reservations_core core = {.created_utc = fuzz_extreme(record[3]), .updated_utc = fuzz_extreme(record[4]),
                              .arrival_min = (uint16_t)(record[5] * 8u), .party = record[6], .status = record[7] % 4u,
                              .texts = record[2], .reserved_core = record[4] % 2u};
    resv_identity(core.reservation, record[1]);
    outside_venue_bench_id(core.event, record[2] % 3u);
    memcpy(core.table, "booth", 5);
    core.table[5] = (char)('0' + record[3] % 4u);
    memcpy(payload, &core, sizeof core);
    return sizeof core;
}

static uint32_t build_requested(const uint8_t *record, bool direct, unsigned char *payload) {
    reservations_requested head = {.change = changes[record[1] % 8u], .kind = record[2] % 6u, .fields = record[3],
                                   .texts = record[4] % 40u, .party = record[6] % 8u, .person = record[7],
                                   .arrival_min = (uint16_t)(record[7] * 6u)};
    uint16_t *lengths[OUTSIDE_VENUE_TEXT_FIELDS] = {&head.name_bytes, &head.phone_bytes, &head.email_bytes, &head.notes_bytes,
                                                     &head.reason_bytes};
    uint32_t total = 0;
    resv_identity(head.resv, record[5]);
    outside_venue_bench_id(head.event, record[5] % 3u);
    for (unsigned field = 0; field < OUTSIDE_VENUE_TEXT_FIELDS; field++) {
        *lengths[field] = (uint16_t)(((record[6] >> field) & 1u) != 0 ? 3u + (record[7] + field * 7u) % 40u : 0u);
        if (record[0] >= 240u && field == 3u) *lengths[field] = (uint16_t)(1000u + record[7] % 40u);
        total += *lengths[field];
    }
    memcpy(payload, &head, sizeof head);
    memset(payload + sizeof head, 'g' + record[1] % 5, total);
    if (direct && record[2] % 5u == 0u && total > 0) total -= 1u;
    return (uint32_t)sizeof head + total;
}

static uint32_t build_book(uint16_t kind, const uint8_t *record, bool direct, unsigned char *payload) {
    reservations_outcome outcome = {.change = changes[record[1] % 8u], .applies = record[2] % 3u, .kind = record[3] % 6u};
    reservations_forgotten forgotten = {.change = outcome.change};
    memset(outcome.reason, 'r', record[4] % 49u);
    if (kind == OUTSIDE_FOREIGN_RESERVATIONS_SET) return build_set(record, payload);
    if (kind == OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED) return build_requested(record, direct, payload);
    if (kind == OUTSIDE_FOREIGN_RESERVATIONS_REMOVED) resv_identity(payload, record[1]);
    if (kind == OUTSIDE_FOREIGN_RESERVATIONS_REMOVED) return 16;
    if (kind == OUTSIDE_FOREIGN_RESERVATIONS_CHANGE_FORGOTTEN) memcpy(payload, &forgotten, sizeof forgotten);
    if (kind == OUTSIDE_FOREIGN_RESERVATIONS_CHANGE_FORGOTTEN) return sizeof forgotten;
    memcpy(payload, &outcome, sizeof outcome);
    return sizeof outcome;
}

fuzz_record outside_venue_fuzz_build(const uint8_t *record, bool direct, unsigned char *payload) {
    fuzz_record built = {.kind = (uint16_t)(OUTSIDE_FOREIGN_CALENDAR_EVENT_SET + record[0] % BENCH_FACT_COUNT)};
    if (record[0] % BENCH_FACT_COUNT < 7) built.length = build_calendar(built.kind, record, direct, payload);
    else built.length = build_book(built.kind, record, direct, payload);
    return built;
}
