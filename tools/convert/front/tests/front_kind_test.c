#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/front/tests/front_build.h"
#include "tools/convert/front/tests/front_kit.h"

enum { MICROS = 1000000, CORR_NOTE = 7 };

static bool converted(ctest_t *test) {
    convert_report report;
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), CONVERT_OK);
    return convert_front_kit_read() > 0;
}

static int front_event(uint16_t kind) {
    return convert_front_kit_find(RAWFILE_EVENT, CLUB_FRONT, kind, 0);
}

static void check_tail(ctest_t *test, int index, uint32_t fixed, const char *tail) {
    size_t length = strlen(tail);
    CHECK(test, index >= 0);
    if (index < 0) return;
    CHECK_EQ_U64(test, convert_front_kit_records[index].bytes, fixed + length);
    CHECK_EQ_MEM(test, convert_front_kit_records[index].copy + fixed, length, tail, length);
}

static void t_opened_becomes_notify_opened(ctest_t *test) {
    notify_opened event;
    build_opened spec = build_opened_of(BUILD_MONEY_KIND, 3);
    uint8_t subject[OLD_NOTIFY_SUBJECT_BYTES];
    int index;
    spec.amount = -4200;
    CHECK(test, convert_front_kit_reset());
    build_log_opened(0, &spec);
    CHECK(test, converted(test));
    index = front_event(NOTIFY_OPENED);
    check_tail(test, index, sizeof event, spec.title);
    if (index < 0) return;
    memcpy(&event, convert_front_kit_records[index].copy, sizeof event);
    build_subject(spec.kind, spec.seed, subject);
    CHECK_EQ_U64(test, event.kind, BUILD_MONEY_KIND);
    CHECK_EQ_U64(test, event.title_bytes, strlen(spec.title));
    CHECK_EQ_I64(test, event.night, spec.night);
    CHECK_EQ_I64(test, event.amount_cents, -4200);
    CHECK_EQ_MEM(test, event.subject, sizeof subject, subject, sizeof subject);
    CHECK_EQ_I64(test, convert_front_kit_records[index].head.time_us, spec.raised * MICROS);
    CHECK_EQ_U64(test, convert_front_kit_records[index].head.cause, 0);
}

static void t_a_32_byte_title_keeps_all_of_it(ctest_t *test) {
    build_opened spec = build_opened_of(BUILD_MONEY_KIND, 1);
    CHECK(test, convert_front_kit_reset());
    spec.title = "Month 2025-05 still not closed";
    CHECK_EQ_U64(test, strlen(spec.title), 30);
    build_log_opened(0, &spec);
    spec.title = "01234567890123456789012345678901";
    spec.seed = 2;
    build_log_opened(0, &spec);
    CHECK(test, converted(test));
    check_tail(test, front_event(NOTIFY_OPENED), sizeof(notify_opened), "Month 2025-05 still not closed");
    check_tail(test, convert_front_kit_find(RAWFILE_EVENT, CLUB_FRONT, NOTIFY_OPENED, front_event(NOTIFY_OPENED) + 1),
               sizeof(notify_opened), spec.title);
}

static void t_done_becomes_notify_done_without_a_note(ctest_t *test) {
    notify_done event;
    int index;
    CHECK(test, convert_front_kit_reset());
    build_log_done(0, 12, 0, BUILD_NOW + 90);
    CHECK(test, converted(test));
    index = front_event(NOTIFY_DONE);
    check_tail(test, index, sizeof event, "");
    if (index < 0) return;
    memcpy(&event, convert_front_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, event.notification, 12);
    CHECK_EQ_U64(test, event.person, BUILD_PERSON);
    CHECK_EQ_U64(test, event.note_bytes, 0);
    CHECK_EQ_I64(test, convert_front_kit_records[index].head.time_us, (int64_t)(BUILD_NOW + 90) * MICROS);
}

static void t_done_with_note_parts_becomes_one_done_with_the_note(ctest_t *test) {
    static const char note[] = "Counted twice by the closing shift; the second count is the right one, see the till slip kept in the folder.";
    notify_done event;
    int index;
    CHECK(test, convert_front_kit_reset());
    build_log_done(CORR_NOTE, 4, (uint16_t)strlen(note), BUILD_NOW + 5);
    build_log_note(CORR_NOTE, 4, note);
    CHECK(test, converted(test));
    CHECK_EQ_U64(test, convert_front_kit_count(RAWFILE_EVENT, CLUB_FRONT, NOTIFY_DONE), 1);
    index = front_event(NOTIFY_DONE);
    check_tail(test, index, sizeof event, note);
    if (index < 0) return;
    memcpy(&event, convert_front_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, event.note_bytes, strlen(note));
    CHECK_EQ_I64(test, convert_front_kit_records[index].head.time_us, (int64_t)(BUILD_NOW + 5) * MICROS);
}

static void t_a_note_of_exactly_160_bytes_arrives_whole(ctest_t *test) {
    char note[OLD_NOTIFY_NOTE_MAX + 1];
    memset(note, 'q', OLD_NOTIFY_NOTE_MAX);
    note[OLD_NOTIFY_NOTE_MAX] = 0;
    CHECK(test, convert_front_kit_reset());
    build_log_done(0, 1, OLD_NOTIFY_NOTE_MAX, BUILD_NOW);
    build_log_note(0, 1, note);
    CHECK(test, converted(test));
    check_tail(test, front_event(NOTIFY_DONE), sizeof(notify_done), note);
}

static void t_rejected_of_mark_done_becomes_refused_request_one(ctest_t *test) {
    notify_refused event;
    int index;
    CHECK(test, convert_front_kit_reset());
    build_log_rejected(0, 9, OLD_NOTIFY_MARK_DONE, NOTIFY_REJECT_UNKNOWN);
    CHECK(test, converted(test));
    index = front_event(NOTIFY_REFUSED);
    check_tail(test, index, sizeof event, "");
    if (index < 0) return;
    memcpy(&event, convert_front_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, event.notification, 9);
    CHECK_EQ_U64(test, event.request, NOTIFY_REQUEST_MARK_DONE);
    CHECK_EQ_U64(test, event.reason, NOTIFY_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, convert_front_kit_count(RAWFILE_EVENT, CLUB_FRONT, NOTIFY_REJECTED), 0);
}

static void t_rejected_of_put_note_becomes_refused_request_two(ctest_t *test) {
    notify_refused event;
    int index;
    CHECK(test, convert_front_kit_reset());
    build_log_rejected(0, 0, OLD_NOTIFY_PUT_NOTE, NOTIFY_REJECT_NOTE_ORDER);
    CHECK(test, converted(test));
    index = front_event(NOTIFY_REFUSED);
    CHECK(test, index >= 0);
    if (index < 0) return;
    memcpy(&event, convert_front_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, event.notification, 0);
    CHECK_EQ_U64(test, event.request, NOTIFY_REQUEST_PUT_NOTE);
    CHECK_EQ_U64(test, event.reason, NOTIFY_REJECT_NOTE_ORDER);
}

static void t_called_becomes_notify_imported_call(ctest_t *test) {
    notify_imported_call call;
    uint32_t corr;
    int index;
    CHECK(test, convert_front_kit_reset());
    corr = convert_front_kit_log_called(BUILD_PERSON, BUILD_NOW + 60);
    build_log_done(corr, 2, 0, BUILD_NOW + 60);
    build_log_rejected(corr, 3, OLD_NOTIFY_MARK_DONE, NOTIFY_REJECT_BAD_FIELD);
    CHECK(test, converted(test));
    index = front_event(NOTIFY_IMPORTED_CALL);
    CHECK(test, index >= 0 && index < front_event(NOTIFY_DONE));
    if (index < 0) return;
    memcpy(&call, convert_front_kit_records[index].copy, sizeof call);
    CHECK_EQ_U64(test, call.person, BUILD_PERSON);
    CHECK_EQ_U64(test, convert_front_kit_records[index].head.cause, 0);
    CHECK_EQ_U64(test, convert_front_kit_records[front_event(NOTIFY_DONE)].head.cause, convert_front_kit_records[index].head.seq);
    CHECK_EQ_U64(test, convert_front_kit_records[front_event(NOTIFY_REFUSED)].head.cause, convert_front_kit_records[index].head.seq);
    CHECK_EQ_I64(test, convert_front_kit_records[front_event(NOTIFY_REFUSED)].head.time_us, (int64_t)(BUILD_NOW + 60) * MICROS);
}

static void t_a_rejection_takes_the_time_of_the_previous_record(ctest_t *test) {
    build_opened spec = build_opened_of(BUILD_MONEY_KIND, 1);
    CHECK(test, convert_front_kit_reset());
    build_log_opened(0, &spec);
    build_log_rejected(0, 1, OLD_NOTIFY_MARK_DONE, NOTIFY_REJECT_NOT_DONE);
    CHECK(test, converted(test));
    CHECK_EQ_I64(test, convert_front_kit_records[front_event(NOTIFY_REFUSED)].head.time_us, spec.raised * MICROS);
}

static void t_the_four_stored_kinds_are_claimed_and_no_other(ctest_t *test) {
    CHECK(test, front_convert_claims(OLD_NOTIFY_OPENED));
    CHECK(test, front_convert_claims(OLD_NOTIFY_DONE));
    CHECK(test, front_convert_claims(OLD_NOTIFY_NOTE_SET));
    CHECK(test, front_convert_claims(OLD_NOTIFY_REJECTED));
    CHECK(test, !front_convert_claims(OLD_NOTIFY_MARK_DONE));
    CHECK(test, !front_convert_claims(OLD_NOTIFY_PUT_NOTE));
    CHECK(test, !front_convert_claims(OLD_NOTIFY_RAISE));
    CHECK(test, !front_convert_claims(OLD_NOTIFY_OPENED + 4));
}

static void t_an_ephemeral_kind_in_a_log_stops_unmapped(ctest_t *test) {
    unsigned char payload[sizeof(old_notify_done_t)] = {0};
    convert_report report;
    CHECK(test, convert_front_kit_reset());
    convert_front_kit_log(OLD_NOTIFY_MARK_DONE, 0, payload, sizeof payload);
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), CONVERT_UNMAPPED);
    CHECK_EQ_U64(test, report.old_type, OLD_NOTIFY_MARK_DONE);
    CHECK(test, convert_front_kit_reset());
    convert_front_kit_log(OLD_NOTIFY_RAISE, 0, payload, sizeof payload);
    CHECK_EQ_I64(test, convert_front_kit_convert(&report), CONVERT_UNMAPPED);
    CHECK_EQ_U64(test, report.old_type, OLD_NOTIFY_RAISE);
}

CTEST_SUITE("front_kind", {"opened_becomes_notify_opened", t_opened_becomes_notify_opened},
            {"a_32_byte_title_keeps_all_of_it", t_a_32_byte_title_keeps_all_of_it},
            {"done_becomes_notify_done_without_a_note", t_done_becomes_notify_done_without_a_note},
            {"done_with_note_parts_becomes_one_done_with_the_note", t_done_with_note_parts_becomes_one_done_with_the_note},
            {"a_note_of_exactly_160_bytes_arrives_whole", t_a_note_of_exactly_160_bytes_arrives_whole},
            {"rejected_of_mark_done_becomes_refused_request_one", t_rejected_of_mark_done_becomes_refused_request_one},
            {"rejected_of_put_note_becomes_refused_request_two", t_rejected_of_put_note_becomes_refused_request_two},
            {"called_becomes_notify_imported_call", t_called_becomes_notify_imported_call},
            {"a_rejection_takes_the_time_of_the_previous_record", t_a_rejection_takes_the_time_of_the_previous_record},
            {"the_four_stored_kinds_are_claimed_and_no_other", t_the_four_stored_kinds_are_claimed_and_no_other},
            {"an_ephemeral_kind_in_a_log_stops_unmapped", t_an_ephemeral_kind_in_a_log_stops_unmapped})
