#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/shared/venue_calendar/src/venue_calendar_glue.h"
#include "systems/venue/shared/venue_calendar/tests/venue_calendar_bench.h"
#include "systems/venue/shared/venue_calendar/tests/venue_calendar_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 4, RECORD_BYTES = 8, PRESET_MAX = 12, PAYLOAD_BYTES = 192, KINDS = 9, SELECT_BYTES = 8 };

static const uint16_t kinds[KINDS] = {CALENDAR_EVENT_SET, CALENDAR_EVENT_NAMED, CALENDAR_EVENT_SLUGGED,
                                      CALENDAR_BRAND_SET, CALENDAR_EVENT_REMOVED, CALENDAR_REJECTED,
                                      CALENDAR_EVENT_SERIES_SET, CALENDAR_SERIES_SET, CALENDAR_SERIES_REMOVED};

static const uint16_t direct_kinds[4] = {CALENDAR_EVENT_NAMED, CALENDAR_EVENT_SLUGGED, CALENDAR_BRAND_SET,
                                         CALENDAR_SERIES_SET};

static const int64_t extremes[16] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, 1796378400, 1796414400, 1796443200,
                                     1796464800, 1774774800, 1792922400, INT64_MAX - 1, INT64_MAX, 7200, 86399,
                                     3155760000};

static venue_calendar_calendar model;
static const venue_calendar_entry *events[VENUE_CALENDAR_EVENTS_CAP];
static const venue_calendar_series_entry *serieses[VENUE_CALENDAR_SERIES_CAP];

static void require(bool holds) {
    if (!holds) abort();
}

static void event_identity(uint8_t identity[16], uint8_t selector) {
    if (selector == 255u) memset(identity, 0, VENUE_CALENDAR_ID_BYTES);
    else calendar_bench_id(identity, selector % 40u);
}

static uint32_t build_event_set(const uint8_t *record, unsigned char *payload) {
    calendar_event_set core = {.start_utc = extremes[record[2] % 16u], .end_utc = extremes[record[3] % 16u],
                               .brand = record[4], .extra_brands = record[5], .status = record[6], .kind = record[7],
                               .flags = (uint8_t)(record[2] ^ record[3])};
    event_identity(core.event_id, record[1]);
    memcpy(payload, &core, sizeof core);
    return sizeof core;
}

static uint32_t build_text(const uint8_t *record, unsigned char *payload) {
    calendar_put_name head = {.text_bytes = record[2] % 57u};
    event_identity(head.event_id, record[1]);
    memcpy(payload, &head, sizeof head);
    memset(payload + sizeof head, record[3], head.text_bytes);
    return (uint32_t)sizeof head + head.text_bytes;
}

static uint32_t build_brand(const uint8_t *record, unsigned char *payload) {
    calendar_brand_set head = {.brand = record[2], .name_bytes = record[3] % 29u, .url_bytes = record[4] % 41u};
    memcpy(payload, &head, sizeof head);
    memset(payload + sizeof head, record[5], (size_t)head.name_bytes + head.url_bytes);
    return (uint32_t)sizeof head + head.name_bytes + head.url_bytes;
}

static uint32_t build_series(const uint8_t *record, unsigned char *payload) {
    calendar_put_series head = {.name_bytes = record[2] % 57u};
    venue_calendar_bench_series_id(head.series_id, record[1] % 70u);
    memcpy(payload, &head, sizeof head);
    memset(payload + sizeof head, record[3], head.name_bytes);
    return (uint32_t)sizeof head + head.name_bytes;
}

static uint32_t build_small(uint16_t kind, const uint8_t *record, unsigned char *payload) {
    calendar_put_event_series link;
    calendar_rejected rejected = {.reason = record[2]};
    if (kind == CALENDAR_SERIES_REMOVED) {
        venue_calendar_bench_series_id(payload, record[1] % 70u);
        return VENUE_CALENDAR_ID_BYTES;
    }
    if (kind == CALENDAR_REJECTED) {
        event_identity(rejected.subject, record[1]);
        memcpy(payload, &rejected, sizeof rejected);
        return sizeof rejected;
    }
    event_identity(link.event_id, record[1]);
    venue_calendar_bench_series_id(link.series_id, record[2] % 12u);
    memcpy(payload, &link, sizeof link);
    if (kind == CALENDAR_EVENT_REMOVED) return VENUE_CALENDAR_ID_BYTES;
    return sizeof link;
}

static uint32_t build(uint16_t kind, const uint8_t *record, unsigned char *payload) {
    if (kind == CALENDAR_EVENT_SET) return build_event_set(record, payload);
    if (kind == CALENDAR_EVENT_NAMED || kind == CALENDAR_EVENT_SLUGGED) return build_text(record, payload);
    if (kind == CALENDAR_BRAND_SET) return build_brand(record, payload);
    if (kind == CALENDAR_SERIES_SET) return build_series(record, payload);
    return build_small(kind, record, payload);
}

static void require_state_equals_model(void) {
    require(memcmp(calendar_bench_calendar(), &model, sizeof model) == 0);
}

static void apply_record(const uint8_t *record, bool stored) {
    unsigned char payload[PAYLOAD_BYTES] = {0};
    uint16_t kind = kinds[record[0] % KINDS];
    uint32_t length = build(kind, record, payload);
    bool valid = stored || model_in_ranges(kind, payload);
    evtest_rc result = venue_calendar_bench_fold(kind, payload, length, stored);
    require(result == (valid ? EVTEST_OK : EVTEST_INVALID));
    if (valid) model_apply(&model, kind, payload, length);
    require_state_equals_model();
}

static uint32_t direct_text(uint16_t kind, const uint8_t *record, unsigned char *payload) {
    calendar_put_name head = {.text_bytes = record[2]};
    ev_head none = {0};
    uint32_t present = record[3] % 120u;
    event_identity(head.event_id, record[1]);
    memcpy(payload, &head, sizeof head);
    memset(payload + sizeof head, 'd', present);
    ev_bytes tail = {.bytes = payload + sizeof head, .len = present};
    if (kind == CALENDAR_EVENT_NAMED) venue_calendar_calendar_on_event_named(bench_calendar_to_change(), &none, &head, tail);
    else venue_calendar_calendar_on_event_slugged(bench_calendar_to_change(), &none, &head, tail);
    return (uint32_t)sizeof head + present;
}

static uint32_t direct_brand(const uint8_t *record, unsigned char *payload) {
    calendar_brand_set head = {.brand = record[2], .name_bytes = record[3], .url_bytes = record[4]};
    ev_head none = {0};
    uint32_t present = record[5] % 120u;
    memcpy(payload, &head, sizeof head);
    memset(payload + sizeof head, 'd', present);
    ev_bytes tail = {.bytes = payload + sizeof head, .len = present};
    venue_calendar_calendar_on_brand_set(bench_calendar_to_change(), &none, &head, tail);
    return (uint32_t)sizeof head + present;
}

static uint32_t direct_series(const uint8_t *record, unsigned char *payload) {
    calendar_put_series head = {.name_bytes = record[2]};
    ev_head none = {0};
    uint32_t present = record[3] % 120u;
    venue_calendar_bench_series_id(head.series_id, record[1] % 70u);
    memcpy(payload, &head, sizeof head);
    memset(payload + sizeof head, 'd', present);
    ev_bytes tail = {.bytes = payload + sizeof head, .len = present};
    venue_calendar_calendar_on_series_set(bench_calendar_to_change(), &none, &head, tail);
    return (uint32_t)sizeof head + present;
}

static void apply_direct(const uint8_t *record) {
    unsigned char payload[PAYLOAD_BYTES] = {0};
    uint16_t kind = direct_kinds[record[0] % 4u];
    uint32_t length;
    if (kind == CALENDAR_BRAND_SET) length = direct_brand(record, payload);
    else if (kind == CALENDAR_SERIES_SET) length = direct_series(record, payload);
    else length = direct_text(kind, record, payload);
    model_apply(&model, kind, payload, length);
    require_state_equals_model();
}

static void check_events(const uint8_t *bytes) {
    venue_calendar_span span = {.from_utc = extremes[bytes[0] % 16u], .to_utc = extremes[bytes[1] % 16u]};
    size_t cap = (bytes[2] & 128u) != 0 ? VENUE_CALENDAR_EVENTS_CAP : 1u + bytes[2] % 8u;
    size_t expected = model_between(&model, span.from_utc, span.to_utc);
    size_t count = venue_calendar_events_between(calendar_bench_calendar(), &span, events, cap);
    require(count == (expected < cap ? expected : cap));
    for (size_t index = 1; index < count; index++) {
        require(events[index - 1]->core.start_utc <= events[index]->core.start_utc);
        if (events[index - 1]->core.start_utc == events[index]->core.start_utc) {
            require(memcmp(events[index - 1]->core.event_id, events[index]->core.event_id, VENUE_CALENDAR_ID_BYTES) < 0);
        }
    }
}

static void check_upcoming(const uint8_t *bytes) {
    venue_calendar_filter filter = {.now_utc = extremes[bytes[0] % 16u], .brand = bytes[1]};
    size_t cap = (bytes[2] & 128u) != 0 ? VENUE_CALENDAR_EVENTS_CAP : 1u + bytes[2] % 8u;
    size_t expected = model_upcoming(&model, filter.now_utc, filter.brand);
    size_t count = venue_calendar_upcoming(calendar_bench_calendar(), &filter, events, cap);
    require(count == (expected < cap ? expected : cap));
    for (size_t index = 1; index < count; index++) {
        require(events[index - 1]->core.start_utc <= events[index]->core.start_utc);
    }
}

static void check_series(const uint8_t *bytes) {
    uint8_t identity[VENUE_CALENDAR_ID_BYTES];
    size_t cap = 1u + bytes[0] % 70u;
    size_t expected = model_series_count(&model);
    size_t count = venue_calendar_series_list(calendar_bench_calendar(), serieses, cap);
    require(count == (expected < cap ? expected : cap));
    for (size_t index = 1; index < count; index++) {
        int by_name = memcmp(serieses[index - 1]->name, serieses[index]->name, VENUE_CALENDAR_TEXT);
        require(by_name <= 0);
        if (by_name == 0) require(memcmp(serieses[index - 1]->series_id, serieses[index]->series_id, VENUE_CALENDAR_ID_BYTES) < 0);
    }
    venue_calendar_bench_series_id(identity, bytes[1] % 70u);
    require(venue_calendar_series_upcoming(calendar_bench_calendar(), identity, extremes[bytes[2] % 16u]) ==
            model_series_upcoming(&model, identity, extremes[bytes[2] % 16u]));
}

static void check_event_at(size_t index) {
    const venue_calendar_entry *entry = venue_calendar_event_at(calendar_bench_calendar(), index);
    bool present = index < VENUE_CALENDAR_EVENTS_CAP && model.events[index].used != 0;
    int32_t night = INT32_MIN;
    require((entry != NULL) == present);
    if (entry == NULL) return;
    if (entry->core.brand != 0) night = eutime_night(entry->core.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    require(venue_calendar_event_night(entry) == night);
}

static void seat_state(const uint8_t *data) {
    if ((data[0] & 2u) != 0) {
        model_fill(&model, data[2] * 2u % (VENUE_CALENDAR_EVENTS_CAP + 1u), data[3] % (VENUE_CALENDAR_SERIES_CAP + 1u));
    }
    if ((data[0] & 4u) != 0) {
        model.n_rejected = UINT32_MAX - data[2] % 3u;
        model.n_series = (data[3] & 64u) != 0 ? 0u : UINT32_MAX - data[3] % 3u;
        if ((data[1] & 16u) != 0) model.n_events = (data[1] & 32u) != 0 ? 0u : UINT32_MAX - data[1] % 3u;
    }
    memcpy(bench_calendar_to_change(), &model, sizeof model);
}

static size_t start_case(const uint8_t *data, size_t size) {
    size_t count = data[1] % (PRESET_MAX + 1u);
    if (count > (size - HEADER_BYTES) / RECORD_BYTES) count = (size - HEADER_BYTES) / RECORD_BYTES;
    require(calendar_bench_open());
    memset(&model, 0, sizeof model);
    seat_state(data);
    for (size_t index = 0; index < count; index++) apply_record(data + HEADER_BYTES + index * RECORD_BYTES, true);
    return HEADER_BYTES + count * RECORD_BYTES;
}

static void run_case(const uint8_t *data, size_t size) {
    uint8_t tail[RECORD_BYTES + SELECT_BYTES] = {0};
    size_t offset = start_case(data, size);
    size_t rest = size - offset < sizeof tail ? size - offset : sizeof tail;
    memcpy(tail, data + offset, rest);
    if ((data[0] & 8u) != 0) apply_direct(tail);
    else apply_record(tail, (data[0] & 1u) != 0);
    check_events(tail + RECORD_BYTES);
    check_upcoming(tail + RECORD_BYTES + 3);
    check_series(tail + RECORD_BYTES + 5);
    check_event_at(tail[RECORD_BYTES + 7] * 4u % 520u);
    if ((data[0] & 14u) == 0) {
        require(calendar_bench_refold());
        require_state_equals_model();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    run_case(data, size);
    return 0;
}
