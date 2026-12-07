#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "tools/convert/venue/old/old_people.h"
#include "tools/convert/venue/tests/venue_kit.h"

enum { NOW = 1767200000, CALLER = 5 };

static void log_text(uint16_t type, uint32_t corr, uint32_t person, const char *text) {
    old_people_text_t old;
    memset(&old, 0, sizeof old);
    old.person = person;
    memcpy(old.text, text, strlen(text));
    kit_log(type, corr, &old, sizeof old);
}

static void log_rejected(uint32_t corr, uint16_t command, uint8_t reason) {
    old_people_rejected_t old;
    memset(&old, 0, sizeof old);
    old.person = 2;
    old.holder = 1;
    old.command = command;
    old.reason = reason;
    kit_log(OLD_PEOPLE_REJECTED, corr, &old, sizeof old);
}

static bool converted(ctest_t *test) {
    convert_report report;
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_OK);
    return kit_read() > 0;
}

static const venue_people_people *folded(ctest_t *test) {
    const venue_people_people *people = convert_venue_kit_state("venue.people");
    CHECK(test, people != NULL);
    return people;
}

static void check_tail(ctest_t *test, int index, uint32_t fixed, const char *tail) {
    size_t length = strlen(tail);
    CHECK(test, index >= 0);
    if (index < 0) return;
    CHECK_EQ_U64(test, convert_venue_kit_records[index].bytes, fixed + length);
    CHECK_EQ_MEM(test, convert_venue_kit_records[index].copy + fixed, length, tail, length);
}

static void text_is(ctest_t *test, core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    CHECK_EQ_U64(test, text.len, length);
    if (text.len == length && length > 0) CHECK_EQ_MEM(test, text.ptr, length, expected, length);
}

static void t_added_becomes_added_with_name(ctest_t *test) {
    people_added event;
    int index;
    CHECK(test, convert_venue_kit_reset());
    log_text(OLD_PEOPLE_ADDED, 0, 1, "Ana");
    CHECK(test, converted(test));
    index = kit_find(PEOPLE_ADDED, 0);
    check_tail(test, index, sizeof event, "Ana");
    if (index < 0) return;
    memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, event.person, 1);
    CHECK_EQ_U64(test, event.name_bytes, 3);
    CHECK_EQ_U64(test, event.email_bytes, 0);
}

static void t_named_becomes_named(ctest_t *test) {
    people_named event;
    int index;
    CHECK(test, convert_venue_kit_reset());
    log_text(OLD_PEOPLE_ADDED, 0, 1, "Ana");
    log_text(OLD_PEOPLE_NAMED, 0, 1, "Ana Lee");
    CHECK(test, converted(test));
    index = kit_find(PEOPLE_NAMED, 0);
    check_tail(test, index, sizeof event, "Ana Lee");
    if (index >= 0) memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, index >= 0 ? event.name_bytes : 0, 7);
    text_is(test, venue_people_name(folded(test), 1), "Ana Lee");
}

static void t_email_set_becomes_email_set(ctest_t *test) {
    int index;
    CHECK(test, convert_venue_kit_reset());
    log_text(OLD_PEOPLE_ADDED, 0, 1, "Ana");
    log_text(OLD_PEOPLE_NAMED, 0, 1, "Ana Lee");
    log_text(OLD_PEOPLE_EMAIL_SET, 0, 1, "ana@example.com");
    CHECK(test, converted(test));
    index = kit_find(PEOPLE_EMAIL_SET, 0);
    check_tail(test, index, sizeof(people_email_set), "ana@example.com");
    CHECK_EQ_U64(test, venue_people_by_email(folded(test), core_str_from_cstr("ana@example.com")), 1);
}

static void t_removed_becomes_removed(ctest_t *test) {
    old_people_ref_t old = {1, 0};
    const venue_people_people *people;
    CHECK(test, convert_venue_kit_reset());
    log_text(OLD_PEOPLE_ADDED, 0, 1, "Ana");
    kit_log(OLD_PEOPLE_REMOVED, 0, &old, sizeof old);
    CHECK(test, converted(test));
    CHECK(test, kit_find(PEOPLE_REMOVED, 0) >= 0);
    people = folded(test);
    CHECK(test, venue_people_exists(people, 1));
    CHECK(test, !venue_people_active(people, 1));
}

static uint8_t request_of(int index) {
    people_rejected event;
    if (index < 0) return 0;
    memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    return event.request;
}

static void t_rejected_maps_its_command_to_the_request(ctest_t *test) {
    uint32_t corr;
    int index;
    CHECK(test, convert_venue_kit_reset());
    corr = kit_log_called(CALLER, NOW);
    log_rejected(corr, OLD_PEOPLE_ADD, 3);
    log_rejected(corr, OLD_PEOPLE_RENAME, 6);
    log_rejected(corr, OLD_PEOPLE_SET_EMAIL, 5);
    log_rejected(corr, OLD_PEOPLE_REMOVE, 7);
    CHECK(test, converted(test));
    index = kit_find(PEOPLE_REJECTED, 0);
    CHECK_EQ_U64(test, request_of(index), PEOPLE_REQUEST_ADD);
    index = kit_find(PEOPLE_REJECTED, index + 1);
    CHECK_EQ_U64(test, request_of(index), PEOPLE_REQUEST_UPDATE);
    index = kit_find(PEOPLE_REJECTED, index + 1);
    CHECK_EQ_U64(test, request_of(index), PEOPLE_REQUEST_UPDATE);
    index = kit_find(PEOPLE_REJECTED, index + 1);
    CHECK_EQ_U64(test, request_of(index), PEOPLE_REQUEST_REMOVE);
    CHECK_EQ_U64(test, folded(test)->n_rejected, 4);
}

static void t_sign_in_rejects_map_to_caller(ctest_t *test) {
    people_rejected event;
    int index;
    CHECK(test, convert_venue_kit_reset());
    log_rejected(0, OLD_PEOPLE_ADD, 1);
    CHECK(test, converted(test));
    index = kit_find(PEOPLE_REJECTED, 0);
    CHECK_EQ_U64(test, request_of(index), PEOPLE_REQUEST_CALLER);
    if (index < 0) return;
    memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, event.person, 2);
    CHECK_EQ_U64(test, event.holder, 1);
    CHECK_EQ_U64(test, event.reason, 1);
    CHECK_EQ_U64(test, convert_venue_kit_records[index].head.cause, 0);
}

static void t_an_added_then_email_set_folds_as_the_old(ctest_t *test) {
    const venue_people_people *people;
    people_added event;
    int index;
    CHECK(test, convert_venue_kit_reset());
    log_text(OLD_PEOPLE_ADDED, 0, 1, "Ana");
    log_text(OLD_PEOPLE_EMAIL_SET, 0, 1, "old@example.com");
    log_text(OLD_PEOPLE_ADDED, 0, 1, "Ana Again");
    log_text(OLD_PEOPLE_EMAIL_SET, 0, 1, "new@example.com");
    CHECK(test, converted(test));
    CHECK_EQ_I64(test, kit_count(PEOPLE_ADDED), 2);
    CHECK_EQ_I64(test, kit_count(PEOPLE_EMAIL_SET), 0);
    index = kit_find(PEOPLE_ADDED, kit_find(PEOPLE_ADDED, 0) + 1);
    check_tail(test, index, sizeof event, "Ana Againnew@example.com");
    people = folded(test);
    text_is(test, venue_people_email(people, 1), "new@example.com");
    text_is(test, venue_people_name(people, 1), "Ana Again");
    CHECK_EQ_U64(test, people->n_rejected, 0);
}

static void t_an_added_alone_keeps_the_email_as_the_old(ctest_t *test) {
    const venue_people_people *people;
    CHECK(test, convert_venue_kit_reset());
    log_text(OLD_PEOPLE_ADDED, 0, 1, "Ana");
    log_text(OLD_PEOPLE_EMAIL_SET, 0, 1, "kept@example.com");
    log_text(OLD_PEOPLE_ADDED, 0, 1, "Ana Again");
    log_text(OLD_PEOPLE_ADDED, 0, 2, "Bo");
    CHECK(test, converted(test));
    people = folded(test);
    text_is(test, venue_people_email(people, 1), "kept@example.com");
    text_is(test, venue_people_name(people, 1), "Ana Again");
    CHECK_EQ_U64(test, venue_people_email(people, 2).len, 0);
    CHECK_EQ_U64(test, people->n_people, 2);
}

static void t_an_unplaceable_added_is_not_joined(ctest_t *test) {
    CHECK(test, convert_venue_kit_reset());
    log_text(OLD_PEOPLE_ADDED, 0, 3, "Far");
    log_text(OLD_PEOPLE_EMAIL_SET, 0, 3, "far@example.com");
    CHECK(test, converted(test));
    CHECK_EQ_I64(test, kit_count(PEOPLE_ADDED), 1);
    CHECK_EQ_I64(test, kit_count(PEOPLE_EMAIL_SET), 1);
    CHECK_EQ_U64(test, folded(test)->n_rejected, 2);
}

static void t_called_becomes_people_imported_call(ctest_t *test) {
    people_imported_call call;
    uint32_t corr;
    int index;
    CHECK(test, convert_venue_kit_reset());
    corr = kit_log_called(CALLER, NOW);
    log_text(OLD_PEOPLE_ADDED, corr, 1, "Ana");
    log_text(OLD_PEOPLE_EMAIL_SET, corr, 1, "ana@example.com");
    CHECK(test, converted(test));
    index = kit_find(PEOPLE_IMPORTED_CALL, 0);
    CHECK(test, index >= 0 && index < kit_find(PEOPLE_ADDED, 0));
    if (index < 0) return;
    memcpy(&call, convert_venue_kit_records[index].copy, sizeof call);
    CHECK_EQ_U64(test, call.person, CALLER);
    CHECK_EQ_I64(test, convert_venue_kit_records[index].head.time_us, (int64_t)NOW * 1000000);
    CHECK_EQ_U64(test, convert_venue_kit_records[kit_find(PEOPLE_ADDED, 0)].head.cause, convert_venue_kit_records[index].head.seq);
    CHECK_EQ_I64(test, convert_venue_kit_records[kit_find(PEOPLE_ADDED, 0)].head.time_us, (int64_t)NOW * 1000000);
}

CTEST_SUITE("venue_people", {"added_becomes_added_with_name", t_added_becomes_added_with_name},
            {"named_becomes_named", t_named_becomes_named},
            {"email_set_becomes_email_set", t_email_set_becomes_email_set},
            {"removed_becomes_removed", t_removed_becomes_removed},
            {"rejected_maps_its_command_to_the_request", t_rejected_maps_its_command_to_the_request},
            {"sign_in_rejects_map_to_caller", t_sign_in_rejects_map_to_caller},
            {"an_added_then_email_set_folds_as_the_old", t_an_added_then_email_set_folds_as_the_old},
            {"an_added_alone_keeps_the_email_as_the_old", t_an_added_alone_keeps_the_email_as_the_old},
            {"an_unplaceable_added_is_not_joined", t_an_unplaceable_added_is_not_joined},
            {"called_becomes_people_imported_call", t_called_becomes_people_imported_call})
