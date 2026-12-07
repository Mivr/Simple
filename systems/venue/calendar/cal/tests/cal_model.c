#include <string.h>

#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/calendar/cal/tests/cal_model.h"

enum { ID_BYTES = 16, TEXT = 56, BRAND_NAME = 28, BRAND_URL = 40 };

typedef struct span {
    const void *bytes;
    uint32_t count;
} span;

static span span_of(const void *bytes, uint32_t count) {
    span made = {bytes, count};
    return made;
}

static void emit(model_result *result, uint16_t kind, span fixed, span tail) {
    model_fact *fact;
    if (result->count >= MODEL_FACTS) return;
    fact = &result->facts[result->count++];
    fact->kind = kind;
    fact->length = fixed.count + tail.count;
    memcpy(fact->bytes, fixed.bytes, fixed.count);
    if (tail.count > 0) memcpy(fact->bytes + fixed.count, tail.bytes, tail.count);
}

static void reject(model_result *result, const uint8_t *subject, uint8_t reason) {
    calendar_rejected fact;
    memset(&fact, 0, sizeof fact);
    memcpy(fact.subject, subject, ID_BYTES);
    fact.reason = reason;
    emit(result, CALENDAR_REJECTED, span_of(&fact, sizeof fact), span_of(NULL, 0));
}

static bool all_zero(const unsigned char *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static int continuation_count(unsigned char lead, uint32_t *minimum, uint32_t *value) {
    if ((lead >> 5) == 6u) {
        *minimum = 0x80;
        *value = lead & 0x1Fu;
        return 1;
    }
    if ((lead >> 4) == 14u) {
        *minimum = 0x800;
        *value = lead & 0x0Fu;
        return 2;
    }
    if ((lead >> 3) == 30u) {
        *minimum = 0x10000;
        *value = lead & 0x07u;
        return 3;
    }
    return -1;
}

static bool decode_at(const unsigned char *bytes, size_t count, size_t *position) {
    uint32_t minimum = 0;
    uint32_t value = 0;
    int more;
    if (bytes[*position] < 0x80) {
        *position += 1;
        return true;
    }
    more = continuation_count(bytes[*position], &minimum, &value);
    if (more < 0 || *position + (size_t)more >= count) return false;
    for (int step = 1; step <= more; step++) {
        unsigned char next = bytes[*position + (size_t)step];
        if ((next & 0xC0u) != 0x80u) return false;
        value = (value << 6) | (next & 0x3Fu);
    }
    *position += (size_t)more + 1u;
    return value >= minimum && value <= 0x10FFFFu && !(value >= 0xD800u && value <= 0xDFFFu);
}

static bool utf8_ok(const unsigned char *bytes, size_t count) {
    size_t position = 0;
    while (position < count) {
        if (!decode_at(bytes, count, &position)) return false;
    }
    return true;
}

bool cal_model_text_ok(const unsigned char *bytes, size_t count) {
    size_t first = 0;
    while (first < count && bytes[first] != 0) first++;
    return all_zero(bytes + first, count - first) && utf8_ok(bytes, first);
}

static int event_index(const venue_calendar_calendar *state, const uint8_t *identity) {
    for (int slot = 0; slot < VENUE_CALENDAR_EVENTS_CAP; slot++) {
        if (state->events[slot].used != 0 && memcmp(state->events[slot].core.event_id, identity, ID_BYTES) == 0) return slot;
    }
    return -1;
}

static int series_index(const venue_calendar_calendar *state, const uint8_t *identity) {
    static const uint8_t nothing[ID_BYTES];
    if (memcmp(identity, nothing, ID_BYTES) == 0) return -1;
    for (int slot = 0; slot < VENUE_CALENDAR_SERIES_CAP; slot++) {
        if (memcmp(state->series[slot].series_id, identity, ID_BYTES) == 0) return slot;
    }
    return -1;
}

static bool padded_same(const char *stored, size_t cap, const unsigned char *text, size_t count) {
    unsigned char padded[TEXT];
    memset(padded, 0, sizeof padded);
    memcpy(padded, text, count);
    return memcmp(stored, padded, cap) == 0 && cap == TEXT;
}

static bool brand_set(const venue_calendar_calendar *state, uint8_t brand) {
    return brand >= 1 && brand <= 8 && state->brands[brand - 1].brand == brand;
}

static bool coorganizers_set(const venue_calendar_calendar *state, uint8_t extra) {
    bool every = true;
    for (unsigned bit = 0; bit < 8; bit++) {
        if ((extra & (1u << bit)) != 0 && !brand_set(state, (uint8_t)(bit + 1u))) every = false;
    }
    return every;
}

static uint8_t core_problem(const venue_calendar_calendar *state, const calendar_put_event *core) {
    if (!brand_set(state, core->brand) || !coorganizers_set(state, core->extra_brands)) return CALENDAR_REJECTED_BAD_BRAND;
    if (core->end_utc < core->start_utc) return CALENDAR_REJECTED_BAD_TIME;
    if (!all_zero(core->reserved, sizeof core->reserved)) return CALENDAR_REJECTED_BAD_TEXT;
    if (core->status > 4 || core->kind > 3 || core->flags > 1) return CALENDAR_REJECTED_BAD_TEXT;
    return 0;
}

static bool event_full(const venue_calendar_calendar *state, const uint8_t *identity) {
    return event_index(state, identity) < 0 && state->n_events >= VENUE_CALENDAR_EVENTS_CAP;
}

static void decide_event(const venue_calendar_calendar *state, const model_input *input, model_result *result) {
    calendar_put_event core;
    uint8_t problem;
    int slot;
    memcpy(&core, input->fixed, sizeof core);
    problem = core_problem(state, &core);
    if (problem == 0 && event_full(state, core.event_id)) problem = CALENDAR_REJECTED_FULL;
    if (problem != 0) {
        reject(result, core.event_id, problem);
        return;
    }
    slot = event_index(state, core.event_id);
    if (slot >= 0 && memcmp(&state->events[slot].core, &core, sizeof core) == 0) return;
    emit(result, CALENDAR_EVENT_SET, span_of(&core, sizeof core), span_of(NULL, 0));
}

static void decide_text(const venue_calendar_calendar *state, const model_input *input, model_result *result) {
    calendar_put_name head;
    bool slug = input->kind == CALENDAR_PUT_SLUG;
    bool shaped;
    int slot;
    memcpy(&head, input->fixed, sizeof head);
    shaped = head.text_bytes <= TEXT && input->tail_bytes == head.text_bytes;
    if (!shaped || !cal_model_text_ok(input->tail, input->tail_bytes)) {
        reject(result, head.event_id, CALENDAR_REJECTED_BAD_TEXT);
        return;
    }
    if (event_full(state, head.event_id)) {
        reject(result, head.event_id, CALENDAR_REJECTED_FULL);
        return;
    }
    slot = event_index(state, head.event_id);
    if (slot >= 0 && padded_same(slug ? state->events[slot].slug : state->events[slot].name, TEXT, input->tail,
                                 input->tail_bytes)) {
        return;
    }
    emit(result, slug ? CALENDAR_EVENT_SLUGGED : CALENDAR_EVENT_NAMED, span_of(&head, sizeof head),
         span_of(input->tail, input->tail_bytes));
}

static bool brand_unchanged(const venue_calendar_calendar *state, const calendar_put_brand *head, const unsigned char *tail) {
    const venue_calendar_brand *stored = &state->brands[head->brand - 1u];
    unsigned char name[BRAND_NAME] = {0};
    unsigned char url[BRAND_URL] = {0};
    memcpy(name, tail, head->name_bytes);
    memcpy(url, tail + head->name_bytes, head->url_bytes);
    return stored->brand == head->brand && memcmp(stored->name, name, sizeof name) == 0 &&
           memcmp(stored->url_base, url, sizeof url) == 0;
}

static uint8_t brand_problem(const calendar_put_brand *head, const model_input *input) {
    bool shaped = head->name_bytes <= BRAND_NAME && head->url_bytes <= BRAND_URL &&
                  input->tail_bytes == (uint32_t)head->name_bytes + head->url_bytes;
    if (head->brand < 1 || head->brand > 8) return CALENDAR_REJECTED_BAD_BRAND;
    if (!all_zero(head->reserved, sizeof head->reserved) || !shaped) return CALENDAR_REJECTED_BAD_TEXT;
    if (!cal_model_text_ok(input->tail, head->name_bytes)) return CALENDAR_REJECTED_BAD_TEXT;
    if (!cal_model_text_ok(input->tail + head->name_bytes, head->url_bytes)) return CALENDAR_REJECTED_BAD_TEXT;
    return 0;
}

static void decide_brand(const venue_calendar_calendar *state, const model_input *input, model_result *result) {
    calendar_put_brand head;
    uint8_t subject[ID_BYTES] = {0};
    uint8_t problem;
    memcpy(&head, input->fixed, sizeof head);
    problem = brand_problem(&head, input);
    if (problem != 0) {
        subject[0] = head.brand;
        reject(result, subject, problem);
        return;
    }
    if (brand_unchanged(state, &head, input->tail)) return;
    emit(result, CALENDAR_BRAND_SET, span_of(&head, sizeof head), span_of(input->tail, input->tail_bytes));
}

static void decide_event_series(const venue_calendar_calendar *state, const model_input *input, model_result *result) {
    calendar_put_event_series link;
    static const uint8_t nothing[ID_BYTES];
    int slot;
    bool none;
    memcpy(&link, input->fixed, sizeof link);
    slot = event_index(state, link.event_id);
    none = memcmp(link.series_id, nothing, ID_BYTES) == 0;
    if (slot < 0 && !none && state->n_events >= VENUE_CALENDAR_EVENTS_CAP) {
        reject(result, link.event_id, CALENDAR_REJECTED_FULL);
        return;
    }
    if (slot < 0 ? none : memcmp(state->events[slot].series, link.series_id, ID_BYTES) == 0) return;
    emit(result, CALENDAR_EVENT_SERIES_SET, span_of(&link, sizeof link), span_of(NULL, 0));
}

static void decide_series(const venue_calendar_calendar *state, const model_input *input, model_result *result) {
    calendar_put_series head;
    static const uint8_t nothing[ID_BYTES];
    int slot;
    memcpy(&head, input->fixed, sizeof head);
    slot = series_index(state, head.series_id);
    if (memcmp(head.series_id, nothing, ID_BYTES) == 0) {
        reject(result, head.series_id, CALENDAR_REJECTED_BAD_SERIES);
    } else if (head.name_bytes > TEXT || input->tail_bytes != head.name_bytes || !cal_model_text_ok(input->tail, input->tail_bytes)) {
        reject(result, head.series_id, CALENDAR_REJECTED_BAD_TEXT);
    } else if (slot < 0 && state->n_series >= VENUE_CALENDAR_SERIES_CAP) {
        reject(result, head.series_id, CALENDAR_REJECTED_FULL);
    } else if (slot < 0 || !padded_same(state->series[slot].name, TEXT, input->tail, input->tail_bytes)) {
        emit(result, CALENDAR_SERIES_SET, span_of(&head, sizeof head), span_of(input->tail, input->tail_bytes));
    }
}

static bool in_gap(const calendar_drop_event_gap *gap, const uint8_t *identity) {
    bool above = (gap->bounds & 1u) != 0 || memcmp(gap->after, identity, ID_BYTES) < 0;
    bool below = (gap->bounds & 2u) != 0 || memcmp(identity, gap->before, ID_BYTES) < 0;
    return above && below;
}

static const uint8_t *member_at(const venue_calendar_calendar *state, int slot, bool series) {
    static const uint8_t nothing[ID_BYTES];
    if (series) {
        const uint8_t *identity = state->series[slot].series_id;
        return memcmp(identity, nothing, ID_BYTES) == 0 ? NULL : identity;
    }
    return state->events[slot].used != 0 ? state->events[slot].core.event_id : NULL;
}

static const uint8_t *gap_member(const venue_calendar_calendar *state, const calendar_drop_event_gap *gap, bool series,
                                 const uint8_t *above) {
    const uint8_t *best = NULL;
    int count = series ? VENUE_CALENDAR_SERIES_CAP : VENUE_CALENDAR_EVENTS_CAP;
    for (int slot = 0; slot < count; slot++) {
        const uint8_t *identity = member_at(state, slot, series);
        if (identity == NULL || !in_gap(gap, identity)) continue;
        if (above != NULL && memcmp(identity, above, ID_BYTES) <= 0) continue;
        if (best == NULL || memcmp(identity, best, ID_BYTES) < 0) best = identity;
    }
    return best;
}

static void decide_gap(const venue_calendar_calendar *state, const model_input *input, model_result *result) {
    calendar_drop_event_gap gap;
    bool series = input->kind == CALENDAR_DROP_SERIES_GAP;
    const uint8_t *last = NULL;
    memcpy(&gap, input->fixed, sizeof gap);
    if (!all_zero(gap.reserved, sizeof gap.reserved) || (gap.bounds & ~3u) != 0) {
        reject(result, gap.after, CALENDAR_REJECTED_BAD_TEXT);
        return;
    }
    for (int round = 0; round < 8; round++) {
        const uint8_t *next = gap_member(state, &gap, series, last);
        if (next == NULL) return;
        emit(result, series ? CALENDAR_SERIES_REMOVED : CALENDAR_EVENT_REMOVED, span_of(next, ID_BYTES), span_of(NULL, 0));
        last = next;
    }
}

static void decide_drop(const venue_calendar_calendar *state, const model_input *input, model_result *result) {
    bool series = input->kind == CALENDAR_DROP_SERIES;
    bool known = series ? series_index(state, input->fixed) >= 0 : event_index(state, input->fixed) >= 0;
    if (known) emit(result, series ? CALENDAR_SERIES_REMOVED : CALENDAR_EVENT_REMOVED, span_of(input->fixed, ID_BYTES), span_of(NULL, 0));
}

typedef void (*decide_fn)(const venue_calendar_calendar *state, const model_input *input, model_result *result);

typedef struct decider {
    uint16_t kind;
    decide_fn decide;
} decider;

static const decider deciders[] = {
    {CALENDAR_PUT_EVENT, decide_event},
    {CALENDAR_PUT_NAME, decide_text},
    {CALENDAR_PUT_SLUG, decide_text},
    {CALENDAR_PUT_BRAND, decide_brand},
    {CALENDAR_PUT_EVENT_SERIES, decide_event_series},
    {CALENDAR_PUT_SERIES, decide_series},
    {CALENDAR_DROP_EVENT, decide_drop},
    {CALENDAR_DROP_SERIES, decide_drop},
    {CALENDAR_DROP_EVENT_GAP, decide_gap},
    {CALENDAR_DROP_SERIES_GAP, decide_gap},
};

void model_decide(const venue_calendar_calendar *state, const model_input *input, model_result *result) {
    result->count = 0;
    for (size_t index = 0; index < sizeof deciders / sizeof deciders[0]; index++) {
        if (deciders[index].kind == input->kind) deciders[index].decide(state, input, result);
    }
}
