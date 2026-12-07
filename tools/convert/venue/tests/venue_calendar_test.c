#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "tools/convert/venue/old/old_calendar.h"
#include "tools/convert/venue/tests/venue_kit.h"

enum { START = 1767225600, END = 1767240000, NOW = 1767200000, PERSON = 3 };

static const kit_record *convert_one(ctest_t *test, uint16_t type, const void *payload, uint16_t kind) {
    convert_report report;
    int found;
    CHECK(test, convert_venue_kit_reset());
    kit_log(type, 0, payload, CONVERT_OLD_PAYLOAD_BYTES);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_OK);
    CHECK(test, kit_read() > 0);
    found = kit_find(kind, 0);
    CHECK(test, found >= 0);
    return found < 0 ? &convert_venue_kit_records[0] : &convert_venue_kit_records[found];
}

static void old_core(old_cal_event_core_t *core) {
    memset(core, 0, sizeof *core);
    kit_identity(core->identity, 1);
    core->start_utc = START;
    core->end_utc = END;
    core->brand = 2;
    core->extra_brands = 5;
    core->status = 1;
    core->kind = 3;
    core->flags = 1;
}

static void t_event_set_keeps_its_core(ctest_t *test) {
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES] = {0};
    old_cal_event_core_t old;
    const kit_record *record;
    old_core(&old);
    memcpy(payload, &old, sizeof old);
    record = convert_one(test, OLD_CAL_EVENT_SET, payload, CALENDAR_EVENT_SET);
    CHECK_EQ_U64(test, record->bytes, sizeof(calendar_event_set));
    CHECK_EQ_MEM(test, record->copy, sizeof old, &old, sizeof old);
    CHECK_EQ_U64(test, record->head.cause, 0);
    CHECK_EQ_I64(test, record->head.time_us, INT64_MIN);
}

static void check_text(ctest_t *test, const kit_record *record, const char *text, const uint8_t *identity) {
    calendar_put_name event;
    size_t length = strlen(text);
    memcpy(&event, record->copy, sizeof event);
    CHECK_EQ_U64(test, record->bytes, sizeof event + length);
    CHECK_EQ_U64(test, event.text_bytes, length);
    CHECK_EQ_MEM(test, event.event_id, sizeof event.event_id, identity, 16);
    CHECK_EQ_MEM(test, record->copy + sizeof event, length, text, length);
}

static void text_case(ctest_t *test, uint16_t type, uint16_t kind, const char *text) {
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES] = {0};
    old_cal_event_text_t old;
    memset(&old, 0, sizeof old);
    kit_identity(old.identity, 9);
    memcpy(old.text, text, strlen(text));
    memcpy(payload, &old, sizeof old);
    check_text(test, convert_one(test, type, payload, kind), text, old.identity);
}

static void t_event_named_becomes_a_text_tail(ctest_t *test) {
    text_case(test, OLD_CAL_EVENT_NAMED, CALENDAR_EVENT_NAMED, "Friday night");
}

static void t_event_slugged_becomes_a_text_tail(ctest_t *test) {
    text_case(test, OLD_CAL_EVENT_SLUGGED, CALENDAR_EVENT_SLUGGED, "friday-night");
}

static void t_series_set_becomes_a_text_tail(ctest_t *test) {
    text_case(test, OLD_CAL_SERIES_SET, CALENDAR_SERIES_SET, "Weekly jam");
}

static void t_a_full_text_keeps_all_its_bytes(ctest_t *test) {
    char text[OLD_CAL_TEXT + 1];
    memset(text, 'x', OLD_CAL_TEXT);
    text[OLD_CAL_TEXT] = 0;
    text_case(test, OLD_CAL_EVENT_NAMED, CALENDAR_EVENT_NAMED, text);
}

static void t_brand_set_becomes_name_and_url_tails(ctest_t *test) {
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES] = {0};
    old_cal_brand_t old;
    calendar_brand_set event;
    const kit_record *record;
    memset(&old, 0, sizeof old);
    old.brand = 4;
    memcpy(old.name, "Cellar", 6);
    memcpy(old.url_base, "https://example.com/e/", 22);
    memcpy(payload, &old, sizeof old);
    record = convert_one(test, OLD_CAL_BRAND_SET, payload, CALENDAR_BRAND_SET);
    memcpy(&event, record->copy, sizeof event);
    CHECK_EQ_U64(test, event.brand, 4);
    CHECK_EQ_U64(test, event.name_bytes, 6);
    CHECK_EQ_U64(test, event.url_bytes, 22);
    CHECK_EQ_U64(test, record->bytes, sizeof event + 28);
    CHECK_EQ_MEM(test, record->copy + sizeof event, 28, "Cellarhttps://example.com/e/", 28);
}

static void id_case(ctest_t *test, uint16_t type, uint16_t kind) {
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES] = {0};
    const kit_record *record;
    kit_identity(payload, 21);
    record = convert_one(test, type, payload, kind);
    CHECK_EQ_U64(test, record->bytes, OLD_CAL_ID_BYTES);
    CHECK_EQ_MEM(test, record->copy, OLD_CAL_ID_BYTES, payload, OLD_CAL_ID_BYTES);
}

static void t_event_removed_keeps_its_id(ctest_t *test) {
    id_case(test, OLD_CAL_EVENT_REMOVED, CALENDAR_EVENT_REMOVED);
}

static void t_series_removed_keeps_its_id(ctest_t *test) {
    id_case(test, OLD_CAL_SERIES_REMOVED, CALENDAR_SERIES_REMOVED);
}

static void t_rejected_keeps_its_reason(ctest_t *test) {
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES] = {0};
    old_cal_rejected_t old;
    calendar_rejected event;
    memset(&old, 0, sizeof old);
    kit_identity(old.identity, 30);
    old.reason = 5;
    memcpy(payload, &old, sizeof old);
    memcpy(&event, convert_one(test, OLD_CAL_REJECTED, payload, CALENDAR_REJECTED)->copy, sizeof event);
    CHECK_EQ_U64(test, event.reason, 5);
    CHECK_EQ_MEM(test, event.subject, 16, old.identity, 16);
}

static void t_event_series_set_keeps_both_ids(ctest_t *test) {
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES] = {0};
    old_cal_event_series_t old;
    const kit_record *record;
    kit_identity(old.identity, 40);
    kit_identity(old.series, 50);
    memcpy(payload, &old, sizeof old);
    record = convert_one(test, OLD_CAL_EVENT_SERIES_SET, payload, CALENDAR_EVENT_SERIES_SET);
    CHECK_EQ_U64(test, record->bytes, sizeof old);
    CHECK_EQ_MEM(test, record->copy, sizeof old, &old, sizeof old);
}

static void t_a_called_event_takes_the_call_time(ctest_t *test) {
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES] = {0};
    old_cal_event_core_t old;
    convert_report report;
    uint32_t corr;
    int call;
    int found;
    old_core(&old);
    memcpy(payload, &old, sizeof old);
    CHECK(test, convert_venue_kit_reset());
    corr = kit_log_called(PERSON, NOW);
    kit_log(OLD_CAL_EVENT_SET, corr, payload, sizeof payload);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_OK);
    CHECK(test, kit_read() > 0);
    call = kit_find(PEOPLE_IMPORTED_CALL, 0);
    found = kit_find(CALENDAR_EVENT_SET, 0);
    CHECK(test, call >= 0 && found > call);
    if (call < 0 || found < 0) return;
    CHECK_EQ_I64(test, convert_venue_kit_records[found].head.time_us, (int64_t)NOW * 1000000);
    CHECK_EQ_U64(test, convert_venue_kit_records[found].head.cause, convert_venue_kit_records[call].head.seq);
}

static void t_converted_calendar_folds_as_the_old(ctest_t *test) {
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES] = {0};
    old_cal_event_core_t core;
    old_cal_event_text_t name;
    const venue_calendar_calendar *state;
    convert_report report;
    old_core(&core);
    memset(&name, 0, sizeof name);
    memcpy(name.identity, core.identity, sizeof name.identity);
    memcpy(name.text, "Open stage", 10);
    CHECK(test, convert_venue_kit_reset());
    memcpy(payload, &core, sizeof core);
    kit_log(OLD_CAL_EVENT_SET, 0, payload, sizeof payload);
    memcpy(payload, &name, sizeof name);
    kit_log(OLD_CAL_EVENT_NAMED, 0, payload, sizeof payload);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_OK);
    state = convert_venue_kit_state("venue.calendar");
    CHECK(test, state != NULL);
    if (state == NULL) return;
    CHECK_EQ_U64(test, state->n_events, 1);
    CHECK_EQ_MEM(test, state->events[0].name, sizeof name.text, name.text, sizeof name.text);
    CHECK_EQ_I64(test, state->events[0].core.start_utc, START);
}

CTEST_SUITE("venue_calendar", {"event_set_keeps_its_core", t_event_set_keeps_its_core},
            {"event_named_becomes_a_text_tail", t_event_named_becomes_a_text_tail},
            {"event_slugged_becomes_a_text_tail", t_event_slugged_becomes_a_text_tail},
            {"series_set_becomes_a_text_tail", t_series_set_becomes_a_text_tail},
            {"a_full_text_keeps_all_its_bytes", t_a_full_text_keeps_all_its_bytes},
            {"brand_set_becomes_name_and_url_tails", t_brand_set_becomes_name_and_url_tails},
            {"event_removed_keeps_its_id", t_event_removed_keeps_its_id},
            {"series_removed_keeps_its_id", t_series_removed_keeps_its_id},
            {"rejected_keeps_its_reason", t_rejected_keeps_its_reason},
            {"event_series_set_keeps_both_ids", t_event_series_set_keeps_both_ids},
            {"a_called_event_takes_the_call_time", t_a_called_event_takes_the_call_time},
            {"converted_calendar_folds_as_the_old", t_converted_calendar_folds_as_the_old})
