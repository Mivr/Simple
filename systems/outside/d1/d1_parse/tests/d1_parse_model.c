#include <string.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_model.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { ID_TEXT = 36, GAP_FROM_LOWEST = 1, GAP_TO_HIGHEST = 2, DIGITS = 4 };

const char *const model_names[4] = {"\"A\"", "\" Тест \"", "\"\"", "null"};
static const char *const kept_names[4] = {"A", "Тест", "", ""};
const char model_prefix[] = "3a3a3a3a-0000-4000-8000-00000000";

typedef struct model_walk {
    uint8_t flags;
    bool has_prev, last_good;
    uint8_t prev[16], last_row[16], after_issued[16];
    uint16_t rows, skipped;
} model_walk;

void model_id_text(uint16_t number, char text[37]) {
    unsigned value = number;
    memcpy(text, model_prefix, sizeof model_prefix - 1);
    for (int digit = ID_TEXT - 1; digit >= ID_TEXT - DIGITS; digit--) {
        text[digit] = (char)('0' + value % 10u);
        value /= 10u;
    }
    text[ID_TEXT] = '\0';
}

static uint8_t nibble(char digit) { return (uint8_t)(digit <= '9' ? digit - '0' : digit - 'a' + 10); }

void model_ident_of(uint16_t number, uint8_t ident[16]) {
    char text[37];
    size_t place = 0;
    model_id_text(number, text);
    memset(ident, 0, 16);
    for (size_t index = 0; index < ID_TEXT; index++) {
        if (text[index] == '-') continue;
        ident[place / 2] = (uint8_t)(ident[place / 2] | nibble(text[index]) << (place % 2 == 0 ? 4 : 0));
        place++;
    }
}

static model_record *add(model_result *result, uint16_t kind, const void *fixed, uint8_t fixed_bytes) {
    model_record *record;
    if (result->record_count >= MODEL_RECORDS_MAX) return NULL;
    record = &result->records[result->record_count++];
    memset(record, 0, sizeof *record);
    record->kind = kind;
    record->fixed_bytes = fixed_bytes;
    memcpy(record->fixed, fixed, fixed_bytes);
    result->commands++;
    return record;
}

static void with_tail(model_record *record, const char *tail) {
    if (record == NULL) return;
    record->tail_bytes = (uint8_t)strlen(tail);
    memcpy(record->tail, tail, record->tail_bytes);
}

static void add_gap(model_result *result, const uint8_t *after, const uint8_t *before, uint8_t bounds) {
    calendar_drop_event_gap gap;
    memset(&gap, 0, sizeof gap);
    if (after != NULL) memcpy(gap.after, after, 16);
    if (before != NULL) memcpy(gap.before, before, 16);
    gap.bounds = bounds;
    (void)add(result, OUTSIDE_FOREIGN_CALENDAR_DROP_SERIES_GAP, &gap, sizeof gap);
}

static void track(model_walk *walk, const uint8_t ident[16]) {
    if (walk->has_prev && memcmp(ident, walk->prev, 16) <= 0) walk->flags &= (uint8_t)~D1_PAGE_GAPS_OK;
    memcpy(walk->prev, ident, 16);
    memcpy(walk->last_row, ident, 16);
    walk->has_prev = true;
}

static void issue(model_walk *walk, model_result *result, const uint8_t ident[16], uint8_t name) {
    calendar_put_series series;
    bool any = (walk->flags & D1_PAGE_ISSUED_ANY) != 0;
    memset(&series, 0, sizeof series);
    memcpy(series.series_id, ident, 16);
    series.name_bytes = (uint16_t)strlen(kept_names[name]);
    with_tail(add(result, OUTSIDE_FOREIGN_CALENDAR_PUT_SERIES, &series, sizeof series), kept_names[name]);
    if ((walk->flags & D1_PAGE_GAPS_OK) != 0) add_gap(result, any ? walk->after_issued : NULL, ident, any ? 0 : GAP_FROM_LOWEST);
    memcpy(walk->after_issued, ident, 16);
    walk->flags |= D1_PAGE_ISSUED_ANY;
}

static void row(model_walk *walk, model_result *result, const model_row *spec) {
    uint8_t ident[16];
    walk->rows++;
    walk->last_good = spec->shape != MODEL_BAD_ID && spec->shape != MODEL_NOT_OBJECT;
    if (walk->last_good) {
        model_ident_of(spec->number, ident);
        track(walk, ident);
    }
    if (spec->shape != MODEL_VALID) {
        walk->skipped++;
        return;
    }
    issue(walk, result, ident, spec->name);
}

static void finish(model_walk *walk, model_result *result) {
    d1_done_page done;
    memset(&done, 0, sizeof done);
    done.verdict = D1_DONE_ROWS;
    if (walk->rows >= MODEL_LIMIT && !walk->last_good) return;
    if (walk->rows < MODEL_LIMIT && (walk->flags & D1_PAGE_GAPS_OK) != 0) {
        if ((walk->flags & D1_PAGE_ISSUED_ANY) != 0) add_gap(result, walk->after_issued, NULL, GAP_TO_HIGHEST);
        else if ((walk->flags & D1_PAGE_EMPTY_OK) != 0) add_gap(result, NULL, NULL, GAP_FROM_LOWEST | GAP_TO_HIGHEST);
        else done.verdict = D1_DONE_EMPTY_REFUSED;
    }
    done.flags = walk->flags;
    done.rows = walk->rows;
    done.skipped = walk->skipped;
    memcpy(done.last_row, walk->last_row, 16);
    memcpy(done.last_issued, walk->after_issued, 16);
    memcpy(result->done, &done, sizeof done);
    result->outcome = OUTCALL_OUTCOME_OK;
}

static uint32_t rows_read(const model_page *page) {
    uint32_t most = page->blob ? (uint32_t)MODEL_SLICE * MODEL_SLICES : MODEL_SLICE;
    return page->count < most ? page->count : most;
}

void model_series(const model_page *page, model_result *result) {
    model_walk walk;
    uint32_t read = rows_read(page);
    memset(result, 0, sizeof *result);
    memset(&walk, 0, sizeof walk);
    walk.flags = page->arg.flags;
    walk.has_prev = page->arg.page > 0;
    memcpy(walk.prev, page->arg.after_row, 16);
    memcpy(walk.after_issued, page->arg.after_issued, 16);
    result->outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    for (uint32_t index = 0; index < read; index++) row(&walk, result, &page->rows[index]);
    if (read == page->count && page->envelope == MODEL_ENVELOPE_GOOD) finish(&walk, result);
}
