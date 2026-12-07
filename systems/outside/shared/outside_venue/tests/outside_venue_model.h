#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_VENUE_TESTS_OUTSIDE_VENUE_MODEL_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_VENUE_TESTS_OUTSIDE_VENUE_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/shared/outside_venue/outside_venue.h"

enum { MODEL_TEXT_BYTES = 1440, MODEL_BLOBS = 256 };

typedef struct model_blob {
    uint32_t change;
    uint16_t lengths[OUTSIDE_VENUE_TEXT_FIELDS];
    uint8_t held;
    char bytes[MODEL_TEXT_BYTES];
} model_blob;

typedef struct model_book {
    outside_venue_record records[OUTSIDE_VENUE_RECORDS_CAP];
    outside_venue_entry entries[OUTSIDE_VENUE_ENTRIES_CAP];
    uint32_t n_records;
    uint32_t last_change;
    uint32_t n_dropped;
    uint32_t n_refused;
    uint32_t used;
    uint32_t n_blobs;
    uint32_t walk_broken;
    model_blob blobs[MODEL_BLOBS];
} model_book;

typedef struct model_outbound {
    uint32_t change;
    bool found;
    uint16_t lengths[OUTSIDE_VENUE_TEXT_FIELDS];
    const char *texts[OUTSIDE_VENUE_TEXT_FIELDS];
} model_outbound;

void model_calendar_apply(outside_venue_calendar *model, uint16_t kind, const unsigned char *payload, uint32_t length);
size_t outside_venue_model_between(const outside_venue_calendar *model, int64_t from_utc, int64_t to_utc);
size_t outside_venue_model_series_count(const outside_venue_calendar *model);

void model_book_apply(model_book *model, uint16_t kind, const unsigned char *payload, uint32_t length);
void model_set_time(int64_t time_us);
bool model_outbound_of(const model_book *model, uint32_t change, model_outbound *out);
bool model_next_outbound(const model_book *model, model_outbound *out);
void model_counts(const model_book *model, outside_venue_tally *out);

#endif
