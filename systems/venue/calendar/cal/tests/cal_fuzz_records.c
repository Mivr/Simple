#include <string.h>

#include "systems/venue/calendar/cal/tests/cal_fuzz.h"

enum { ID_POOL = 10, SERIES_POOL = 8, TEXT_POOL = 11, TAIL_AT = 0 };

_Alignas(8) unsigned char cal_fuzz_payload[FUZZ_PAYLOAD_CAP];

static const uint16_t input_kinds[10] = {CALENDAR_PUT_EVENT, CALENDAR_PUT_NAME, CALENDAR_PUT_SLUG, CALENDAR_PUT_BRAND,
                                         CALENDAR_DROP_EVENT, CALENDAR_PUT_EVENT_SERIES, CALENDAR_PUT_SERIES,
                                         CALENDAR_DROP_SERIES, CALENDAR_DROP_EVENT_GAP, CALENDAR_DROP_SERIES_GAP};

static const uint16_t fact_kinds[9] = {CALENDAR_EVENT_SET, CALENDAR_EVENT_NAMED, CALENDAR_EVENT_SLUGGED,
                                       CALENDAR_BRAND_SET, CALENDAR_EVENT_REMOVED, CALENDAR_REJECTED,
                                       CALENDAR_EVENT_SERIES_SET, CALENDAR_SERIES_SET, CALENDAR_SERIES_REMOVED};

static const int64_t times[12] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, 1796378400, 1796414400, 1796443200, 7200,
                                  INT64_MAX - 1, INT64_MAX, 3155760000};

typedef struct pooled_text {
    const unsigned char *bytes;
    uint32_t length;
} pooled_text;

static const unsigned char accented[] = {'C', 'a', 'f', 0xC3, 0xA9, ' ', 0xE2, 0x82, 0xAC};
static const unsigned char broken[] = {'a', 0xFF};
static const unsigned char after_nul[] = {'a', 0, 'b'};
static const unsigned char cut[] = {0xE2, 0x82};
static const unsigned char surrogate[] = {0xED, 0xA0, 0x80};
static const unsigned char padded[] = {'o', 'k', 0, 0, 0};
static const unsigned char widest[] = {'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z',
                                       'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z',
                                       'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z', 'z',
                                       'z', 'z'};
static const unsigned char plain[] = {'I', 'n', 'v', 'e', 'n', 't', 'e', 'd'};
static const unsigned char longer[] = {'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y',
                                       'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y',
                                       'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y', 'y'};

static pooled_text text_of(uint8_t selector) {
    static const pooled_text pool[TEXT_POOL] = {
        {NULL, 0}, {plain, sizeof plain}, {accented, sizeof accented}, {broken, sizeof broken},
        {after_nul, sizeof after_nul}, {cut, sizeof cut}, {surrogate, sizeof surrogate}, {padded, sizeof padded},
        {widest, sizeof widest}, {plain, 4}, {longer, sizeof longer}};
    return pool[selector % TEXT_POOL];
}

uint16_t fuzz_kind_of(uint8_t selector, bool input) {
    return input ? input_kinds[selector % 10u] : fact_kinds[selector % 9u];
}

int64_t cal_fuzz_time(uint8_t selector) {
    return times[selector % 12u];
}

static void event_id(uint8_t *identity, uint8_t selector) {
    selector = (uint8_t)(selector % ID_POOL);
    memset(identity, selector == 1 ? 0xFF : 0, 16);
    if (selector >= 2) cal_bench_id(identity, selector - 1u);
}

static void series_id(uint8_t *identity, uint8_t selector) {
    selector = (uint8_t)(selector % SERIES_POOL);
    bench_series_id(identity, selector);
}

static fuzz_record build_event(uint16_t kind, const uint8_t *seed) {
    calendar_put_event core = {.start_utc = cal_fuzz_time(seed[2]), .end_utc = cal_fuzz_time(seed[3]), .brand = (uint8_t)(seed[4] % 11u),
                               .extra_brands = seed[5], .status = (uint8_t)(seed[6] % 7u), .kind = (uint8_t)(seed[7] % 6u),
                               .flags = (uint8_t)(seed[8] % 4u)};
    event_id(core.event_id, seed[1]);
    if (seed[9] == 0xFF) core.reserved[seed[10] % 3u] = 1;
    if (seed[11] % 4u != 0u && core.start_utc < INT64_MAX - 8) core.end_utc = core.start_utc + (int64_t)(seed[12] % 8u);
    memcpy(cal_fuzz_payload, &core, sizeof core);
    return (fuzz_record){kind, sizeof core, 0};
}

static fuzz_record build_text(uint16_t kind, const uint8_t *seed) {
    calendar_put_name head = {0};
    pooled_text text = text_of(seed[2]);
    event_id(head.event_id, seed[1]);
    head.text_bytes = (uint16_t)text.length;
    if (seed[13] % 8u == 0u) head.text_bytes = (uint16_t)(seed[14] % 70u);
    memcpy(cal_fuzz_payload, &head, sizeof head);
    if (text.length > 0) memcpy(cal_fuzz_payload + sizeof head, text.bytes, text.length);
    return (fuzz_record){kind, sizeof head, text.length};
}

static fuzz_record build_brand(uint16_t kind, const uint8_t *seed) {
    calendar_put_brand head = {.brand = (uint8_t)(seed[1] % 11u)};
    pooled_text name = text_of(seed[2]);
    pooled_text url = text_of(seed[3]);
    if (name.length > 28u) name.length = 28u;
    head.name_bytes = (uint8_t)name.length;
    head.url_bytes = (uint8_t)url.length;
    if (seed[13] % 8u == 0u) head.name_bytes = (uint8_t)(seed[14] % 40u);
    if (seed[9] == 0xFF) head.reserved[seed[10] % 5u] = 1;
    memcpy(cal_fuzz_payload, &head, sizeof head);
    if (name.length > 0) memcpy(cal_fuzz_payload + sizeof head, name.bytes, name.length);
    if (url.length > 0) memcpy(cal_fuzz_payload + sizeof head + name.length, url.bytes, url.length);
    return (fuzz_record){kind, sizeof head, name.length + url.length};
}

static fuzz_record build_series(uint16_t kind, const uint8_t *seed) {
    calendar_put_series head = {0};
    pooled_text text = text_of(seed[2]);
    series_id(head.series_id, seed[1]);
    head.name_bytes = (uint16_t)text.length;
    if (seed[13] % 8u == 0u) head.name_bytes = (uint16_t)(seed[14] % 70u);
    memcpy(cal_fuzz_payload, &head, sizeof head);
    if (text.length > 0) memcpy(cal_fuzz_payload + sizeof head, text.bytes, text.length);
    return (fuzz_record){kind, sizeof head, text.length};
}

static fuzz_record build_small(uint16_t kind, const uint8_t *seed) {
    calendar_put_event_series link;
    calendar_rejected rejected = {.reason = (uint8_t)(seed[2] % 8u)};
    if (kind == CALENDAR_PUT_EVENT_SERIES || kind == CALENDAR_EVENT_SERIES_SET) {
        event_id(link.event_id, seed[1]);
        series_id(link.series_id, seed[2]);
        memcpy(cal_fuzz_payload, &link, sizeof link);
        return (fuzz_record){kind, sizeof link, 0};
    }
    if (kind == CALENDAR_REJECTED) {
        event_id(rejected.subject, seed[1]);
        memcpy(cal_fuzz_payload, &rejected, sizeof rejected);
        return (fuzz_record){kind, sizeof rejected, 0};
    }
    if (kind == CALENDAR_DROP_SERIES || kind == CALENDAR_SERIES_REMOVED) series_id(cal_fuzz_payload, seed[1]);
    else event_id(cal_fuzz_payload, seed[1]);
    return (fuzz_record){kind, 16, 0};
}

static fuzz_record build_gap(uint16_t kind, const uint8_t *seed) {
    calendar_drop_event_gap gap = {.bounds = (uint8_t)(seed[3] % 6u)};
    if (kind == CALENDAR_DROP_SERIES_GAP) {
        series_id(gap.after, seed[1]);
        series_id(gap.before, seed[2]);
    } else {
        event_id(gap.after, seed[1]);
        event_id(gap.before, seed[2]);
    }
    if (seed[9] == 0xFF) gap.reserved[seed[10] % 7u] = 1;
    memcpy(cal_fuzz_payload, &gap, sizeof gap);
    return (fuzz_record){kind, sizeof gap, 0};
}

typedef fuzz_record (*builder_fn)(uint16_t kind, const uint8_t *seed);

typedef struct builder {
    uint16_t kind;
    builder_fn build;
} builder;

static const builder builders[] = {
    {CALENDAR_PUT_EVENT, build_event},          {CALENDAR_EVENT_SET, build_event},
    {CALENDAR_PUT_NAME, build_text},            {CALENDAR_PUT_SLUG, build_text},
    {CALENDAR_EVENT_NAMED, build_text},         {CALENDAR_EVENT_SLUGGED, build_text},
    {CALENDAR_PUT_BRAND, build_brand},          {CALENDAR_BRAND_SET, build_brand},
    {CALENDAR_PUT_SERIES, build_series},        {CALENDAR_SERIES_SET, build_series},
    {CALENDAR_DROP_EVENT_GAP, build_gap},       {CALENDAR_DROP_SERIES_GAP, build_gap},
};

fuzz_record fuzz_build(uint16_t kind, const uint8_t *seed) {
    memset(cal_fuzz_payload, 0, sizeof cal_fuzz_payload);
    for (size_t index = 0; index < sizeof builders / sizeof builders[0]; index++) {
        if (builders[index].kind == kind) return builders[index].build(kind, seed);
    }
    return build_small(kind, seed);
}
