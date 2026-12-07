#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/shared/outside_venue/tests/outside_venue_bench.h"

static void pack(outside_venue_bench_sample *sample, uint16_t kind, const void *fixed, uint32_t length) {
    memset(sample, 0, sizeof *sample);
    sample->kind = kind;
    memcpy(sample->bytes, fixed, length);
    sample->length = length;
}

static void tail(outside_venue_bench_sample *sample, const char *text) {
    memcpy(sample->bytes + sample->length, text, strlen(text));
    sample->length += (uint32_t)strlen(text);
}

static void event_sample(outside_venue_bench_sample *sample, unsigned number) {
    calendar_event_set core = outside_venue_bench_core(number, outside_venue_bench_start(number), 0, 1);
    core.end_utc = core.start_utc + 7 * BENCH_HOUR;
    pack(sample, OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core);
}

static void text_sample(outside_venue_bench_sample *sample, uint16_t kind, const char *text) {
    calendar_put_name head = {.text_bytes = (uint16_t)strlen(text)};
    outside_venue_bench_id(head.event_id, 1);
    pack(sample, kind, &head, sizeof head);
    tail(sample, text);
}

static void series_sample(outside_venue_bench_sample *sample, unsigned number, const char *name) {
    calendar_put_series head = {.name_bytes = (uint16_t)strlen(name)};
    outside_venue_bench_series_id(head.series_id, number);
    pack(sample, OUTSIDE_FOREIGN_CALENDAR_SERIES_SET, &head, sizeof head);
    tail(sample, name);
}

static void calendar_more(outside_venue_bench_sample *sample, unsigned index) {
    calendar_drop_event gone;
    calendar_drop_series dropped;
    outside_venue_bench_id(gone.event_id, 2);
    outside_venue_bench_series_id(dropped.series_id, 4);
    switch (index) {
    case 5: event_sample(sample, 2); break;
    case 6: pack(sample, OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED, &gone, sizeof gone); break;
    case 7: series_sample(sample, 4, "Quiet Mondays"); break;
    default: pack(sample, OUTSIDE_FOREIGN_CALENDAR_SERIES_REMOVED, &dropped, sizeof dropped);
    }
}

static void calendar_sample(outside_venue_bench_sample *sample, unsigned index) {
    calendar_put_event_series link;
    outside_venue_bench_id(link.event_id, 1);
    outside_venue_bench_series_id(link.series_id, 3);
    switch (index) {
    case 0: event_sample(sample, 1); break;
    case 1: text_sample(sample, OUTSIDE_FOREIGN_CALENDAR_EVENT_NAMED, "Velvet Night"); break;
    case 2: text_sample(sample, OUTSIDE_FOREIGN_CALENDAR_EVENT_SLUGGED, "velvet-night"); break;
    case 3: pack(sample, OUTSIDE_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link); break;
    case 4: series_sample(sample, 3, "Velvet Fridays"); break;
    default: calendar_more(sample, index);
    }
}

static void request_sample(outside_venue_bench_sample *sample, unsigned index) {
    outside_venue_bench_texts notes = {{NULL, NULL, NULL, "Window seat", NULL}};
    outside_venue_bench_texts reason = {{NULL, NULL, NULL, NULL, "Guest called"}};
    uint8_t fields = RESERVATIONS_CHANGE_PARTY | RESERVATIONS_CHANGE_NOTES;
    reservations_requested update = outside_venue_bench_request(1, 1, RESERVATIONS_KIND_UPDATE, fields);
    reservations_requested cancel = outside_venue_bench_request(1, 2, RESERVATIONS_KIND_CANCEL, RESERVATIONS_CHANGE_STATUS);
    update.party = 5;
    update.texts = RESERVATIONS_TEXT_BIT_NOTES;
    cancel.texts = RESERVATIONS_TEXT_BIT_REASON;
    memset(sample, 0, sizeof *sample);
    sample->kind = OUTSIDE_FOREIGN_RESERVATIONS_REQUESTED;
    if (index == 10) sample->length = outside_venue_bench_pack_request(&update, &notes, sample->bytes);
    else sample->length = outside_venue_bench_pack_request(&cancel, &reason, sample->bytes);
}

static void core_sample(outside_venue_bench_sample *sample, unsigned reservation, const char *table) {
    reservations_core record = outside_venue_bench_record(reservation, 1, table);
    pack(sample, OUTSIDE_FOREIGN_RESERVATIONS_SET, &record, sizeof record);
}

static void failed_sample(outside_venue_bench_sample *sample) {
    reservations_outcome failed = {.change = 2};
    memcpy(failed.reason, "website: busy", 13);
    pack(sample, OUTSIDE_FOREIGN_RESERVATIONS_FAILED, &failed, sizeof failed);
}

static void removed_sample(outside_venue_bench_sample *sample) {
    reservations_removal gone;
    outside_venue_bench_resv_id(gone.reservation, 2);
    pack(sample, OUTSIDE_FOREIGN_RESERVATIONS_REMOVED, &gone, sizeof gone);
}

static void reservation_sample(outside_venue_bench_sample *sample, unsigned index) {
    reservations_outcome applied = {.change = 1, .applies = 1};
    reservations_forgotten forgotten = {.change = 1};
    switch (index) {
    case 9: core_sample(sample, 1, "booth-1"); break;
    case 10:
    case 11: request_sample(sample, index); break;
    case 12: pack(sample, OUTSIDE_FOREIGN_RESERVATIONS_APPLIED, &applied, sizeof applied); break;
    case 13: failed_sample(sample); break;
    case 14: pack(sample, OUTSIDE_FOREIGN_RESERVATIONS_CHANGE_FORGOTTEN, &forgotten, sizeof forgotten); break;
    case 15: core_sample(sample, 2, "booth-2"); break;
    default: removed_sample(sample);
    }
}

void outside_venue_bench_sample_of(unsigned index, outside_venue_bench_sample *sample) {
    if (index < 9) calendar_sample(sample, index);
    else reservation_sample(sample, index);
}
