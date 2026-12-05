#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "tools/convert/books/tests/books_build.h"
#include "tools/convert/books/tests/books_kit.h"

enum { MICROS = 1000000 };

static const int64_t BIG = 9000000000000000001LL;

static const char NAME[] = "Example Payer";
static const char REFERENCE[] = "REF 0001";
static const char PARTY[] = "XX00TEST00000000";
static const char NOTE[] = "Matched by hand after the statement arrived.";

static const build_texts LINE = {NAME, REFERENCE, NULL, NULL, NULL, NULL, PARTY};

static bool run_ok(ctest_t *test) {
    convert_report report;
    convert_rc result = kit_convert(&report);
    CHECK_EQ_I64(test, result, CONVERT_OK);
    if (result != CONVERT_OK) {
        CHECK_EQ_STR(test, report.field, "none");
        return false;
    }
    return kit_read() > 0;
}

static void same_after(ctest_t *test, uint16_t type, uint16_t kind, const void *old, uint32_t bytes) {
    int index = kit_one(type, old, bytes, kind);
    CHECK(test, index >= 0);
    if (index < 0) return;
    CHECK_EQ_I64(test, kit_records[index].bytes, bytes);
    CHECK_EQ_MEM(test, kit_payload(kind, 0), bytes, old, bytes);
}

static void t_account_set_is_copied(ctest_t *test) {
    old_bankbook_account_t old;
    memset(&old, 0, sizeof old);
    old.account = 2;
    old.kind = 1;
    old.currency = 978;
    old.opened_day = BUILD_DAY;
    old.iban_len = 4;
    old.label_len = 3;
    memcpy(old.label, "lbl", 3);
    memcpy(old.iban, "XX00", 4);
    same_after(test, OLD_BANKBOOK_ACCOUNT_SET, BOOKS_BANKBOOK_ACCOUNT_SET, &old, sizeof old);
}

static void t_statement_set_keeps_every_amount(ctest_t *test) {
    old_bankbook_statement_t old;
    memset(&old, 0, sizeof old);
    old.statement = 3;
    old.account = 1;
    old.source = 1;
    old.opening_cents = BIG;
    old.closing_cents = -BIG;
    old.n_lines = 4000000000u;
    same_after(test, OLD_BANKBOOK_STATEMENT_SET, BOOKS_BANKBOOK_STATEMENT_SET, &old, sizeof old);
}

static void t_line_set_joins_three_texts_and_keeps_amounts(ctest_t *test) {
    books_bankbook_line_set event;
    const unsigned char *payload;
    CHECK(test, kit_reset());
    build_line(0, 9, &LINE);
    if (!run_ok(test)) return;
    payload = kit_payload(BOOKS_BANKBOOK_LINE_SET, 0);
    memcpy(&event, payload, sizeof event);
    CHECK_EQ_I64(test, event.amount_cents, 12345);
    CHECK_EQ_I64(test, event.balance_cents, 54321);
    CHECK_EQ_U64(test, event.name_len, sizeof NAME - 1u);
    CHECK_EQ_U64(test, event.reference_len, sizeof REFERENCE - 1u);
    CHECK_EQ_U64(test, event.party_account_len, sizeof PARTY - 1u);
    CHECK_EQ_MEM(test, payload + sizeof event + sizeof NAME - 1u, sizeof REFERENCE - 1u, REFERENCE, sizeof REFERENCE - 1u);
}

static void t_line_amounts_are_not_wrapped(ctest_t *test) {
    old_bankbook_line_t old;
    books_bankbook_line_set event;
    memset(&old, 0, sizeof old);
    old.line = 1;
    old.statement = 1;
    old.account = 1;
    old.rows = 1;
    old.seq = 1;
    old.amount_cents = BIG;
    old.balance_cents = -BIG;
    CHECK(test, kit_one(OLD_BANKBOOK_LINE_SET, &old, sizeof old, BOOKS_BANKBOOK_LINE_SET) >= 0);
    memcpy(&event, kit_payload(BOOKS_BANKBOOK_LINE_SET, 0), sizeof event);
    CHECK_EQ_I64(test, event.amount_cents, BIG);
    CHECK_EQ_I64(test, event.balance_cents, -BIG);
}

static char long_text[130];

static const char *long_of(size_t length, char letter) {
    memset(long_text, letter, length);
    long_text[length] = 0;
    return long_text;
}

static void log_base(void) {
    old_bankbook_account_t account;
    old_bankbook_statement_t statement;
    memset(&account, 0, sizeof account);
    account.account = 1;
    account.kind = 1;
    account.currency = 978;
    account.opened_day = BUILD_DAY;
    account.iban_len = 4;
    account.label_len = 3;
    memcpy(account.iban, "XX00", 4);
    memcpy(account.label, "lbl", 3);
    kit_log(OLD_BANKBOOK_ACCOUNT_SET, 0, &account, sizeof account);
    memset(&statement, 0, sizeof statement);
    statement.statement = 1;
    statement.account = 1;
    statement.source = 1;
    statement.from_day = BUILD_DAY;
    statement.to_day = BUILD_DAY + 30;
    statement.n_lines = 1;
    kit_log(OLD_BANKBOOK_STATEMENT_SET, 0, &statement, sizeof statement);
}

static void log_cut_line(uint32_t line, uint8_t name_len) {
    old_bankbook_line_t old;
    kit_text cut = {OLD_BANKBOOK_TEXT_SET, 1, line, OLD_BANKBOOK_TEXT_NAME, long_of(name_len, 'n'), 1};
    memset(&old, 0, sizeof old);
    old.line = line;
    old.statement = 1;
    old.account = 1;
    old.kind = 3;
    old.rows = 1;
    old.seq = 1;
    old.name_len = name_len;
    kit_log(OLD_BANKBOOK_LINE_SET, 1, &old, sizeof old);
    (void)kit_log_text(&cut);
}

static void t_bankbook_text_set_alone_is_one_text_event(ctest_t *test) {
    books_bankbook_text_set event;
    kit_text whole = {OLD_BANKBOOK_TEXT_SET, 2, 1, OLD_BANKBOOK_TEXT_NAME, NULL, 255};
    CHECK(test, kit_reset());
    log_base();
    log_cut_line(1, 100);
    whole.text = long_of(100, 'n');
    CHECK(test, kit_log_text(&whole) > 0);
    if (!run_ok(test)) return;
    memcpy(&event, kit_payload(BOOKS_BANKBOOK_TEXT_SET, 0), sizeof event);
    CHECK_EQ_U64(test, event.line, 1);
    CHECK_EQ_U64(test, event.text_bytes, 100);
}

static void t_bankbook_rejected_maps_each_command(ctest_t *test) {
    static const uint16_t REQUESTS[] = {1, 2, 3, 3, 7};
    CHECK(test, kit_reset());
    for (uint16_t command = 0x1000; command <= 0x1004; command++) {
        old_bankbook_rejected_t old = {4, BUILD_DAY, command, 5, 6, 0};
        kit_log(OLD_BANKBOOK_REJECTED, 0, &old, sizeof old);
    }
    if (!run_ok(test)) return;
    for (int index = 0; index < 5; index++) {
        books_bankbook_rejected event;
        memcpy(&event, kit_payload(BOOKS_BANKBOOK_REJECTED, index), sizeof event);
        CHECK_EQ_U64(test, event.request, REQUESTS[index]);
        CHECK_EQ_U64(test, event.reason, 5);
    }
}

static void t_bankbook_voided_moves_its_time_to_the_head(ctest_t *test) {
    old_bankbook_void_t old = {7, 1, 2, 0, 5, 0, BUILD_STAMP};
    books_bankbook_voided event;
    int index = kit_one(OLD_BANKBOOK_VOIDED, &old, sizeof old, BOOKS_BANKBOOK_VOIDED);
    CHECK(test, index >= 0);
    memcpy(&event, kit_payload(BOOKS_BANKBOOK_VOIDED, 0), sizeof event);
    CHECK_EQ_U64(test, event.target, 7);
    CHECK_EQ_U64(test, event.person, 5);
    CHECK_EQ_I64(test, kit_records[index].head.time_us, (int64_t)BUILD_STAMP * MICROS);
}

static void t_member_with_a_note_gets_it_after_its_group(ctest_t *test) {
    books_recon_member_added event;
    const unsigned char *payload;
    CHECK(test, kit_reset());
    build_member(1, 4, NULL);
    build_member(1, 4, NOTE);
    build_text(OLD_RECON_TEXT_SET, 1, 4, OLD_RECON_TEXT_NOTE, NOTE);
    if (!run_ok(test)) return;
    CHECK_EQ_I64(test, kit_count(BOOKS_RECON_MEMBER_ADDED), 2);
    memcpy(&event, kit_payload(BOOKS_RECON_MEMBER_ADDED, 0), sizeof event);
    CHECK_EQ_I64(test, event.amount_cents, 5000);
    CHECK_EQ_U64(test, event.note_len, 0);
    payload = kit_payload(BOOKS_RECON_MEMBER_ADDED, 1);
    memcpy(&event, payload, sizeof event);
    CHECK_EQ_I64(test, event.amount_cents, -5000);
    CHECK_EQ_U64(test, event.note_len, sizeof NOTE - 1u);
    CHECK_EQ_MEM(test, payload + sizeof event, sizeof NOTE - 1u, NOTE, sizeof NOTE - 1u);
}

static void t_member_amount_is_not_wrapped(ctest_t *test) {
    old_recon_member_t old;
    books_recon_member_added event;
    memset(&old, 0, sizeof old);
    old.match = 1;
    old.kind = 1;
    old.amount_cents = -BIG;
    old.decided_utc = BUILD_STAMP;
    CHECK(test, kit_one(OLD_RECON_MEMBER_ADDED, &old, sizeof old, BOOKS_RECON_MEMBER_ADDED) >= 0);
    memcpy(&event, kit_payload(BOOKS_RECON_MEMBER_ADDED, 0), sizeof event);
    CHECK_EQ_I64(test, event.amount_cents, -BIG);
}

static void t_dissolved_carries_its_reason(ctest_t *test) {
    books_recon_dissolved event;
    const unsigned char *payload;
    CHECK(test, kit_reset());
    build_dissolve(0, 4, NOTE);
    if (!run_ok(test)) return;
    payload = kit_payload(BOOKS_RECON_DISSOLVED, 0);
    memcpy(&event, payload, sizeof event);
    CHECK_EQ_U64(test, event.match, 4);
    CHECK_EQ_U64(test, event.reason_len, sizeof NOTE - 1u);
    CHECK_EQ_MEM(test, payload + sizeof event, sizeof NOTE - 1u, NOTE, sizeof NOTE - 1u);
}

static void t_recon_text_set_alone_is_one_text_event(ctest_t *test) {
    books_recon_text_set event;
    old_recon_member_t old;
    kit_text cut = {OLD_RECON_TEXT_SET, 1, 1, OLD_RECON_TEXT_NOTE, long_of(100, 'r'), 1};
    kit_text whole = {OLD_RECON_TEXT_SET, 2, 1, OLD_RECON_TEXT_NOTE, long_of(100, 'r'), 255};
    CHECK(test, kit_reset());
    memset(&old, 0, sizeof old);
    old.match = 1;
    old.kind = 1;
    old.ref = 1;
    old.amount_cents = 100;
    old.night = BUILD_NIGHT;
    old.note_len = 100;
    old.decided_utc = BUILD_STAMP;
    kit_log(OLD_RECON_MEMBER_ADDED, 1, &old, sizeof old);
    CHECK(test, kit_log_text(&cut) > 0);
    CHECK(test, kit_log_text(&whole) > 0);
    if (!run_ok(test)) return;
    memcpy(&event, kit_payload(BOOKS_RECON_TEXT_SET, 0), sizeof event);
    CHECK_EQ_U64(test, event.match, 1);
    CHECK_EQ_U64(test, event.text_bytes, 100);
}

static void t_recon_rejected_maps_each_command(ctest_t *test) {
    static const uint16_t REQUESTS[] = {5, 6, 5, 6};
    static const uint8_t KINDS[] = {0, 0, 1, 2};
    CHECK(test, kit_reset());
    for (int index = 0; index < 4; index++) {
        uint16_t command = (uint16_t)(index < 2 ? 0x1010 + index : 0x1012);
        old_recon_rejected_t old = {4, 5, command, 3, KINDS[index], 0};
        kit_log(OLD_RECON_REJECTED, 0, &old, sizeof old);
    }
    if (!run_ok(test)) return;
    for (int index = 0; index < 4; index++) {
        books_recon_rejected event;
        memcpy(&event, kit_payload(BOOKS_RECON_REJECTED, index), sizeof event);
        CHECK_EQ_U64(test, event.request, REQUESTS[index]);
    }
}

static void t_fiscal_device_set_is_copied(ctest_t *test) {
    old_fiscal_device_t old;
    memset(&old, 0, sizeof old);
    old.device = 1;
    old.register_kind = 1;
    old.vendor = 1;
    old.serial_len = 4;
    old.label_len = 3;
    memcpy(old.label, "lbl", 3);
    memcpy(old.serial, "SN01", 4);
    old.mirror = 1;
    same_after(test, OLD_FISCAL_DEVICE_SET, BOOKS_FISCAL_DEVICE_SET, &old, sizeof old);
}

static void t_fiscal_report_keeps_every_amount(ctest_t *test) {
    old_fiscal_report_t old;
    memset(&old, 0, sizeof old);
    old.device = 1;
    old.kind = 1;
    old.currency = 978;
    old.source = 1;
    for (int index = 0; index < OLD_FISCAL_AMOUNTS; index++) old.amounts[index] = BIG + (int64_t)index * 3;
    old.rates[1] = 2000;
    same_after(test, OLD_FISCAL_REPORT_SET, BOOKS_FISCAL_REPORT_SET, &old, sizeof old);
}

static void t_fiscal_rejected_maps_each_command(ctest_t *test) {
    CHECK(test, kit_reset());
    for (uint16_t command = 0x1020; command <= 0x1021; command++) {
        old_fiscal_rejected_t old = {BUILD_DAY, command, 1, 2, 3, 4, {0}};
        kit_log(OLD_FISCAL_REJECTED, 0, &old, sizeof old);
    }
    if (!run_ok(test)) return;
    for (int index = 0; index < 2; index++) {
        books_fiscal_rejected event;
        memcpy(&event, kit_payload(BOOKS_FISCAL_REJECTED, index), sizeof event);
        CHECK_EQ_U64(test, event.request, (uint64_t)9 + (uint64_t)index);
    }
}

static void t_month_marked_moves_its_time_to_the_head(ctest_t *test) {
    old_monthend_mark_t old;
    books_monthend_marked event;
    int index;
    memset(&old, 0, sizeof old);
    old.month_day = BUILD_DAY;
    old.item = 2;
    old.action = 1;
    old.person = 5;
    old.decided_utc = BUILD_STAMP;
    memcpy(old.note, "checked", 7);
    index = kit_one(OLD_MONTHEND_MARKED, &old, sizeof old, BOOKS_MONTHEND_MARKED);
    CHECK(test, index >= 0);
    memcpy(&event, kit_payload(BOOKS_MONTHEND_MARKED, 0), sizeof event);
    CHECK_EQ_I64(test, event.month_day, BUILD_DAY);
    CHECK_EQ_STR(test, event.note, "checked");
    CHECK_EQ_I64(test, kit_records[index].head.time_us, (int64_t)BUILD_STAMP * MICROS);
}

static void t_month_closed_keeps_every_figure(ctest_t *test) {
    old_monthend_close_t old;
    books_monthend_closed event;
    int64_t figures[7];
    memset(&old, 0, sizeof old);
    old.month_day = BUILD_DAY;
    old.decided_utc = BUILD_STAMP;
    memcpy(figures, &old.figures, sizeof figures);
    for (int index = 0; index < 7; index++) figures[index] = (index % 2 ? -BIG : BIG) + (int64_t)index;
    memcpy(&old.figures, figures, sizeof figures);
    CHECK(test, kit_one(OLD_MONTHEND_CLOSED, &old, sizeof old, BOOKS_MONTHEND_CLOSED) >= 0);
    memcpy(&event, kit_payload(BOOKS_MONTHEND_CLOSED, 0), sizeof event);
    CHECK_EQ_MEM(test, &event.figures, sizeof figures, figures, sizeof figures);
}

static void t_month_reopened_carries_its_note(ctest_t *test) {
    old_monthend_reopen_t old;
    books_monthend_reopened event;
    memset(&old, 0, sizeof old);
    old.month_day = BUILD_DAY;
    old.person = 5;
    old.decided_utc = BUILD_STAMP;
    memcpy(old.note, "reopened", 8);
    CHECK(test, kit_one(OLD_MONTHEND_REOPENED, &old, sizeof old, BOOKS_MONTHEND_REOPENED) >= 0);
    memcpy(&event, kit_payload(BOOKS_MONTHEND_REOPENED, 0), sizeof event);
    CHECK_EQ_STR(test, event.note, "reopened");
    CHECK_EQ_U64(test, event.person, 5);
}

static void t_month_class_set_is_copied(ctest_t *test) {
    old_monthend_class_t old;
    memset(&old, 0, sizeof old);
    memcpy(old.eik, "123456789", 9);
    old.class_kind = 2;
    old.person = 5;
    same_after(test, OLD_MONTHEND_CLASS_SET, BOOKS_MONTHEND_CLASS_SET, &old, sizeof old);
}

static void t_month_rejected_maps_each_command(ctest_t *test) {
    static const uint16_t REQUESTS[] = {8, 12, 13, 11};
    CHECK(test, kit_reset());
    for (uint16_t command = 0x1030; command <= 0x1033; command++) {
        old_monthend_rejected_t old = {BUILD_DAY, command, 2, 3, {0}};
        kit_log(OLD_MONTHEND_REJECTED, 0, &old, sizeof old);
    }
    if (!run_ok(test)) return;
    for (int index = 0; index < 4; index++) {
        books_monthend_rejected event;
        memcpy(&event, kit_payload(BOOKS_MONTHEND_REJECTED, index), sizeof event);
        CHECK_EQ_U64(test, event.request, REQUESTS[index]);
    }
}

static void t_a_cut_line_text_is_text_missing(ctest_t *test) {
    books_bankbook_line_set event;
    kit_text text = {OLD_BANKBOOK_TEXT_SET, 0, 9, OLD_BANKBOOK_TEXT_NAME, long_of(100, 'n'), 1};
    old_bankbook_line_t old;
    memset(&old, 0, sizeof old);
    old.line = 9;
    old.statement = 1;
    old.account = 1;
    old.kind = 3;
    old.rows = 1;
    old.seq = 1;
    old.name_len = 100;
    CHECK(test, kit_reset());
    kit_log(OLD_BANKBOOK_LINE_SET, 0, &old, sizeof old);
    CHECK_EQ_U64(test, kit_log_text(&text), 1);
    if (!run_ok(test)) return;
    memcpy(&event, kit_payload(BOOKS_BANKBOOK_LINE_SET, 0), sizeof event);
    CHECK_EQ_U64(test, event.name_len, 0);
    CHECK(test, event.text_missing != 0);
}

static void t_a_recon_note_in_a_later_group_stops(ctest_t *test) {
    convert_report report;
    CHECK(test, kit_reset());
    build_member(1, 4, NOTE);
    build_text(OLD_RECON_TEXT_SET, 2, 4, OLD_RECON_TEXT_NOTE, NOTE);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_MAPPING);
    CHECK(test, report.field != NULL);
}

CTEST_SUITE("books_convert_books", {"account_set_is_copied", t_account_set_is_copied},
            {"statement_set_keeps_every_amount", t_statement_set_keeps_every_amount},
            {"line_set_joins_three_texts_and_keeps_amounts", t_line_set_joins_three_texts_and_keeps_amounts},
            {"line_amounts_are_not_wrapped", t_line_amounts_are_not_wrapped},
            {"bankbook_text_set_alone_is_one_text_event", t_bankbook_text_set_alone_is_one_text_event},
            {"bankbook_rejected_maps_each_command", t_bankbook_rejected_maps_each_command},
            {"bankbook_voided_moves_its_time_to_the_head", t_bankbook_voided_moves_its_time_to_the_head},
            {"member_with_a_note_gets_it_after_its_group", t_member_with_a_note_gets_it_after_its_group},
            {"member_amount_is_not_wrapped", t_member_amount_is_not_wrapped},
            {"dissolved_carries_its_reason", t_dissolved_carries_its_reason},
            {"recon_text_set_alone_is_one_text_event", t_recon_text_set_alone_is_one_text_event},
            {"recon_rejected_maps_each_command", t_recon_rejected_maps_each_command},
            {"fiscal_device_set_is_copied", t_fiscal_device_set_is_copied},
            {"fiscal_report_keeps_every_amount", t_fiscal_report_keeps_every_amount},
            {"fiscal_rejected_maps_each_command", t_fiscal_rejected_maps_each_command},
            {"month_marked_moves_its_time_to_the_head", t_month_marked_moves_its_time_to_the_head},
            {"month_closed_keeps_every_figure", t_month_closed_keeps_every_figure},
            {"month_reopened_carries_its_note", t_month_reopened_carries_its_note},
            {"month_class_set_is_copied", t_month_class_set_is_copied},
            {"month_rejected_maps_each_command", t_month_rejected_maps_each_command},
            {"a_cut_line_text_is_text_missing", t_a_cut_line_text_is_text_missing},
            {"a_recon_note_in_a_later_group_stops", t_a_recon_note_in_a_later_group_stops})
