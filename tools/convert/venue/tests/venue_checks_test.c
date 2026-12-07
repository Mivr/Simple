#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "tools/convert/venue/old/old_calendar.h"
#include "tools/convert/venue/old/old_feedback.h"
#include "tools/convert/venue/old/old_people.h"
#include "tools/convert/venue/old/old_staff.h"
#include "tools/convert/venue/tests/venue_resv_kit.h"

enum { NOW = 1767200000, PERSON = 2 };

static const uint16_t STORED[] = {
    OLD_CAL_EVENT_SET,     OLD_CAL_EVENT_NAMED,       OLD_CAL_EVENT_SLUGGED,    OLD_CAL_BRAND_SET,
    OLD_CAL_EVENT_REMOVED, OLD_CAL_REJECTED,          OLD_CAL_EVENT_SERIES_SET, OLD_CAL_SERIES_SET,
    OLD_CAL_SERIES_REMOVED, OLD_PEOPLE_ADDED,         OLD_PEOPLE_NAMED,         OLD_PEOPLE_EMAIL_SET,
    OLD_PEOPLE_REMOVED,    OLD_PEOPLE_REJECTED,       OLD_RESV_SET,             OLD_RESV_CANCELLED_AT,
    OLD_RESV_TEXT_SET,     OLD_RESV_REMOVED,          OLD_RESV_CHANGED_OUTSIDE, OLD_RESV_REQUESTED,
    OLD_RESV_REQUEST_TEXT_SET, OLD_RESV_APPLIED,      OLD_RESV_FAILED,          OLD_RESV_CHANGE_FORGOTTEN,
    OLD_RESV_REJECTED,
};

static const uint16_t FEEDBACK_AND_STAFF[] = {
    OLD_REQUESTS_OPENED,       OLD_REQUESTS_TITLE_PART,  OLD_REQUESTS_BODY_PART,   OLD_REQUESTS_EDITED,
    OLD_REQUESTS_STATUS_SET,   OLD_REQUESTS_COMMENTED,   OLD_REQUESTS_COMMENT_PART, OLD_REQUESTS_REJECTED,
    OLD_SHIFTS_POSITION_SET,   OLD_SHIFTS_DEFAULTS_STAGED, OLD_SHIFTS_DEFAULTS_SET, OLD_SHIFTS_ROW_SET,
    OLD_SHIFTS_ROW_DROPPED,    OLD_SHIFTS_NOTE_SET,      OLD_SHIFTS_EVENT_FROZEN,  OLD_SHIFTS_REJECTED,
    OLD_CONTRACTS_CONTRACT_SET, OLD_CONTRACTS_ROLE_SET,  OLD_CONTRACTS_APPROVED,   OLD_CONTRACTS_REJECTED,
    OLD_CONTRACTS_PLANNED_SET,
};

static const uint16_t NOT_CLAIMED_STORED[] = {0x0301, 0x0304, 0x0348, 0x0600, 0x0607, 0x0610, 0x0613,
                                              0x0648, 0x064F, 0x0655, 0x063F, 0x0660, 0};

static const uint16_t NOT_CLAIMED[] = {0x0100, 0x0105, 0x0119, 0x0200, 0x0203, 0x0245, 0x0300, 0x0348,
                                       0x0400, 0x0407, 0x044B, 0x0540, 0x0F40, 0x0F00, 0};

static void log_calendar(void) {
    old_cal_event_core_t core;
    old_cal_event_text_t name;
    memset(&core, 0, sizeof core);
    kit_identity(core.identity, 1);
    core.start_utc = NOW;
    core.end_utc = NOW + 3600;
    core.brand = 1;
    kit_log(OLD_CAL_EVENT_SET, 0, &core, sizeof core);
    memset(&name, 0, sizeof name);
    memcpy(name.identity, core.identity, sizeof name.identity);
    memcpy(name.text, "Night", 5);
    kit_log(OLD_CAL_EVENT_NAMED, 0, &name, sizeof name);
}

static void log_person(uint32_t corr, uint16_t type, uint32_t person, const char *text) {
    old_people_text_t old;
    memset(&old, 0, sizeof old);
    old.person = person;
    memcpy(old.text, text, strlen(text));
    kit_log(type, corr, &old, sizeof old);
}

static void log_mixed(void) {
    uint32_t corr;
    log_calendar();
    corr = kit_log_called(PERSON, NOW);
    log_person(corr, OLD_PEOPLE_ADDED, 1, "Ana");
    log_person(corr, OLD_PEOPLE_EMAIL_SET, 1, "ana@example.com");
    resv_kit_set(1, RESERVATIONS_TEXT_BIT_NAME);
    resv_kit_text(1, RESERVATIONS_FIELD_NAME, "Ana");
    corr = kit_log_called(PERSON, NOW + 5);
    resv_kit_requested(corr, 1, 0);
}

static void check_record(ctest_t *test, const kit_record *record) {
    const ev_entry *entry = evwire_kind_entry(&club_application, (uint16_t)(record->system - 1u), record->head.kind);
    CHECK(test, entry != NULL);
    if (entry == NULL) return;
    CHECK_EQ_I64(test, evcat_layout(entry, record->copy, record->bytes), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(entry, record->copy, record->bytes), EVCAT_VALID);
}

static void t_every_converted_record_passes_layout_and_values(ctest_t *test) {
    convert_report report;
    int count;
    int checked = 0;
    CHECK(test, convert_venue_kit_reset());
    log_mixed();
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_OK);
    count = kit_read();
    CHECK(test, count > 0);
    for (int index = 0; index < count; index++) {
        if (convert_venue_kit_records[index].type != RAWFILE_EVENT) continue;
        check_record(test, &convert_venue_kit_records[index]);
        checked++;
    }
    CHECK_EQ_I64(test, checked, (int64_t)report.events);
    CHECK_EQ_I64(test, checked, 7);
}

typedef struct delivery {
    uint16_t system;
    const ev_entry *entry;
} delivery;

static const delivery DELIVERIES[] = {
    {CLUB_MONEY, &calendar_event_set_entry},   {CLUB_OUTSIDE, &calendar_event_set_entry},
    {CLUB_MONEY, &calendar_event_named_entry}, {CLUB_OUTSIDE, &calendar_event_named_entry},
    {CLUB_FRONT, &people_added_entry},         {CLUB_MONEY, &people_added_entry},
    {CLUB_OUTSIDE, &reservations_set_entry},   {CLUB_OUTSIDE, &reservations_requested_entry},
};

enum { DELIVERY_COUNT = sizeof DELIVERIES / sizeof DELIVERIES[0] };

static void check_copy(ctest_t *test, const kit_record *record, uint32_t order) {
    CHECK(test, order < DELIVERY_COUNT);
    if (order >= DELIVERY_COUNT) return;
    CHECK_EQ_U64(test, record->system, DELIVERIES[order].system + 1u);
    CHECK(test, evwire_kind_entry(&club_application, DELIVERIES[order].system, record->head.kind) == DELIVERIES[order].entry);
}

static void t_system_numbers_are_the_club_applications(ctest_t *test) {
    convert_report report;
    int count;
    uint32_t copies = 0;
    CHECK_EQ_U64(test, VENUE_CONVERT_SYSTEM, CLUB_VENUE);
    CHECK(test, convert_venue_kit_reset());
    log_mixed();
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_OK);
    CHECK_EQ_U64(test, report.deliveries, 8);
    count = kit_read();
    CHECK(test, count > 1);
    for (int index = 0; index < count; index++) {
        if (convert_venue_kit_records[index].type == RAWFILE_EVENT) CHECK_EQ_U64(test, convert_venue_kit_records[index].system, 1);
        if (convert_venue_kit_records[index].type == RAWFILE_RECEIVED) check_copy(test, &convert_venue_kit_records[index], copies++);
    }
    CHECK_EQ_U64(test, copies, 8);
    if (count > 1) CHECK_EQ_U64(test, convert_venue_kit_records[count - 1].copy[0], CLUB_SYSTEMS);
}

static void t_a_value_out_of_range_stops_with_kind_field_and_value(ctest_t *test) {
    convert_report report;
    CHECK(test, convert_venue_kit_reset());
    log_person(0, OLD_PEOPLE_ADDED, 0, "Nobody");
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_RANGE);
    CHECK_EQ_U64(test, report.system, CLUB_VENUE);
    CHECK_EQ_U64(test, report.kind, PEOPLE_ADDED);
    CHECK(test, report.field != NULL);
    if (report.field != NULL) CHECK_EQ_STR(test, report.field, "person");
    CHECK_EQ_U64(test, report.value, 0);
}

static void t_a_layout_failure_stops_with_its_kind(ctest_t *test) {
    convert_report report;
    old_cal_event_core_t core;
    memset(&core, 0, sizeof core);
    kit_identity(core.identity, 1);
    core.brand = 1;
    core.reserved[1] = 9;
    CHECK(test, convert_venue_kit_reset());
    kit_log(OLD_CAL_EVENT_SET, 0, &core, sizeof core);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_LAYOUT);
    CHECK_EQ_U64(test, report.kind, CALENDAR_EVENT_SET);
    CHECK_EQ_I64(test, report.validity, EVCAT_NOT_ZERO);
}

static void t_another_version_is_unmapped(ctest_t *test) {
    convert_report report;
    old_people_ref_t removed = {1, 0};
    kit_old old = {OLD_PEOPLE_REMOVED, 2, 0, &removed, sizeof removed};
    CHECK(test, convert_venue_kit_reset());
    kit_log_raw(&old);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_UNMAPPED);
    CHECK_EQ_U64(test, report.old_type, OLD_PEOPLE_REMOVED);
}

static void t_bytes_past_the_old_payload_stop(ctest_t *test) {
    convert_report report;
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES] = {0};
    payload[0] = 1;
    payload[sizeof(old_people_ref_t)] = 1;
    CHECK(test, convert_venue_kit_reset());
    kit_log(OLD_PEOPLE_REMOVED, 0, payload, sizeof payload);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_U64(test, report.old_type, OLD_PEOPLE_REMOVED);
}

static void t_old_reserved_bytes_without_a_place_stop(ctest_t *test) {
    convert_report report;
    old_people_text_t old;
    memset(&old, 0, sizeof old);
    old.person = 1;
    old.reserved[2] = 4;
    memcpy(old.text, "Ana", 3);
    CHECK(test, convert_venue_kit_reset());
    kit_log(OLD_PEOPLE_ADDED, 0, &old, sizeof old);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_MAPPING);
    old.reserved[2] = 0;
    CHECK(test, convert_venue_kit_reset());
    kit_log(OLD_PEOPLE_ADDED, 0, &old, sizeof old);
    old.reserved[0] = 1;
    kit_log(OLD_PEOPLE_NAMED, 0, &old, sizeof old);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_U64(test, report.old_type, OLD_PEOPLE_NAMED);
}

static void t_an_unknown_command_in_a_rejection_stops(ctest_t *test) {
    convert_report report;
    old_people_rejected_t people = {1, 0, 0x0204, 1, 0};
    old_resv_rejected_t resv;
    CHECK(test, convert_venue_kit_reset());
    kit_log(OLD_PEOPLE_REJECTED, 0, &people, sizeof people);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_MAPPING);
    memset(&resv, 0, sizeof resv);
    resv.command = OLD_RESV_FAIL + 1;
    resv.reason = 1;
    CHECK(test, convert_venue_kit_reset());
    kit_log(OLD_RESV_REJECTED, 0, &resv, sizeof resv);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_U64(test, report.old_type, OLD_RESV_REJECTED);
}

static void t_claims_exactly_the_25_stored_kinds(ctest_t *test) {
    for (size_t index = 0; index < sizeof STORED / sizeof STORED[0]; index++) {
        CHECK(test, venue_convert_claims(STORED[index]));
    }
    for (size_t index = 0; index < sizeof NOT_CLAIMED / sizeof NOT_CLAIMED[0]; index++) {
        CHECK(test, !venue_convert_claims(NOT_CLAIMED[index]));
    }
    CHECK_EQ_U64(test, sizeof STORED / sizeof STORED[0], 25);
}

static void t_claims_the_21_feedback_and_staff_kinds(ctest_t *test) {
    for (size_t index = 0; index < sizeof FEEDBACK_AND_STAFF / sizeof FEEDBACK_AND_STAFF[0]; index++) {
        CHECK(test, venue_convert_claims(FEEDBACK_AND_STAFF[index]));
    }
    for (size_t index = 0; index < sizeof NOT_CLAIMED_STORED / sizeof NOT_CLAIMED_STORED[0]; index++) {
        CHECK(test, !venue_convert_claims(NOT_CLAIMED_STORED[index]));
    }
    CHECK_EQ_U64(test, sizeof FEEDBACK_AND_STAFF / sizeof FEEDBACK_AND_STAFF[0], 21);
}

static void t_a_mapping_has_no_second_pass(ctest_t *test) {
    convert_mapping mapping = venue_convert_mapping(&kit_venue);
    CHECK(test, mapping.claims != NULL && mapping.record != NULL && mapping.flush != NULL);
    CHECK(test, mapping.after == NULL);
    CHECK(test, mapping.context == &kit_venue);
}

CTEST_SUITE("venue_checks",
            {"every_converted_record_passes_layout_and_values", t_every_converted_record_passes_layout_and_values},
            {"system_numbers_are_the_club_applications", t_system_numbers_are_the_club_applications},
            {"a_value_out_of_range_stops_with_kind_field_and_value",
             t_a_value_out_of_range_stops_with_kind_field_and_value},
            {"a_layout_failure_stops_with_its_kind", t_a_layout_failure_stops_with_its_kind},
            {"another_version_is_unmapped", t_another_version_is_unmapped},
            {"bytes_past_the_old_payload_stop", t_bytes_past_the_old_payload_stop},
            {"old_reserved_bytes_without_a_place_stop", t_old_reserved_bytes_without_a_place_stop},
            {"an_unknown_command_in_a_rejection_stops", t_an_unknown_command_in_a_rejection_stops},
            {"claims_exactly_the_25_stored_kinds", t_claims_exactly_the_25_stored_kinds},
            {"claims_the_21_feedback_and_staff_kinds", t_claims_the_21_feedback_and_staff_kinds},
            {"a_mapping_has_no_second_pass", t_a_mapping_has_no_second_pass})
