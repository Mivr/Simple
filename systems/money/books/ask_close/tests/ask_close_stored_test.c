#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/ask_close/tests/ask_close_bench.h"

static void spoil_counts(uint32_t count) {
    ask_bench_images images = ask_bench_world();
    images.months->n_months = count;
    images.book->n_accounts = count;
    images.fiscal->n_devices = count;
    images.invoices->n_records = count;
}

static bool world(uint32_t count) {
    if (!ask_close_ask_bench_seeded()) return false;
    spoil_counts(count);
    return true;
}

static bool sends_report(const char *arguments, const books_monthend_submit_fiscal_report *request) {
    ask_bench_record record = {.fixed = request, .fixed_bytes = sizeof *request};
    return ask_bench_sends(ASK_CLOSE_REPORT, arguments, BOOKS_MONTHEND_SUBMIT_FISCAL_REPORT, &record);
}

static void t_counts_past_the_caps_are_read_as_full(ctest_t *test) {
    books_monthend_submit_fiscal_report request = ask_bench_report_of(BOOKS_DEVICES_MAX, BOOKS_REPORT_VAT,
                                                                      ASK_BENCH_NOVEMBER);
    books_monthend_confirm waiver = ask_bench_confirm_of(ASK_BENCH_NOVEMBER, BOOKS_ITEM_STATEMENTS, BOOKS_MARK_WAIVE);
    ask_bench_record record = {.fixed = &waiver, .fixed_bytes = sizeof waiver};
    CHECK(test, world(UINT32_MAX));
    request.file = BOOKS_FILES_MAX;
    CHECK(test, sends_report("{\"device\":\"8\",\"kind\":\"vat\",\"file_id\":8192}", &request));
    waiver.subject = BOOKS_ACCOUNTS_MAX;
    waiver.note_len = 1;
    waiver.note[0] = 'x';
    CHECK(test, ask_bench_sends(ASK_CLOSE_CONFIRM, "{\"item\":\"statements\",\"mark\":\"waive\",\"account\":\"16\","
                                                   "\"note\":\"x\"}",
                                BOOKS_MONTHEND_CONFIRM, &record));
    CHECK(test, world(0x80000000u));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_REPORT, "{\"device\":\"9\",\"kind\":\"vat\"}",
                                  "device: give a device label or id from devices."));
}

static void t_counts_below_an_id_refuse_it(ctest_t *test) {
    CHECK(test, world(1));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_REPORT, "{\"device\":\"2\",\"kind\":\"vat\"}",
                                  "device: give a device label or id from devices."));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_REPORT, "{\"device\":\"gate-b\",\"kind\":\"vat\"}",
                                  "device: give a device label or id from devices."));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_REPORT, "{\"device\":\"1\",\"kind\":\"vat\",\"file_id\":2}",
                                  "file_id: no file 2."));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_CONFIRM, "{\"item\":\"statements\",\"mark\":\"waive\",\"account\":\"2\","
                                                     "\"note\":\"x\"}",
                                  "account: give an account label or id from books accounts."));
    CHECK(test, world(0));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_REPORT, "{\"device\":\"1\",\"kind\":\"vat\"}",
                                  "device: give a device label or id from devices."));
}

static void t_a_closed_month_is_found_in_any_table(ctest_t *test) {
    books_answered answered = ask_bench_read_of(ASK_BENCH_SEPTEMBER, 1);
    CHECK(test, world(0));
    answered.outcome = BOOKS_OUTCOME_REFUSED;
    answered.reason = BOOKS_MONTHEND_REJECT_NOT_CLOSED;
    answered.part = BOOKS_PART_FISCAL;
    CHECK(test, ask_bench_answers(ASK_CLOSE_EXPORT, "{\"month\":\"2026-09\",\"part\":\"fiscal\"}", &answered, NULL));
    CHECK(test, world(UINT32_MAX));
    ask_bench_world().months->months[MONTHEND_MONTHS_CAP - 1u] = ask_bench_world().months->months[0];
    answered = ask_bench_read_of(ASK_BENCH_SEPTEMBER, 1);
    answered.part = BOOKS_PART_FISCAL;
    CHECK(test, ask_bench_answers(ASK_CLOSE_EXPORT, "{\"month\":\"2026-09\",\"part\":\"fiscal\"}", &answered, NULL));
}

static void t_a_stored_label_past_its_room_is_cut(ctest_t *test) {
    books_answered taken;
    CHECK(test, world(2));
    ask_bench_world().fiscal->devices[1].label_len = UINT8_MAX;
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_REPORT, "{\"device\":\"gate-b\",\"kind\":\"vat\"}",
                                  "device: give a device label or id from devices."));
    memcpy(ask_bench_world().fiscal->devices[1].label, "gate-b-long-name", 16);
    memset(&taken, 0, sizeof taken);
    taken.outcome = BOOKS_OUTCOME_REFUSED;
    taken.refusal = ASK_CLOSE_REFUSAL_LABEL_TAKEN;
    taken.subject = 2;
    taken.device = 1;
    CHECK(test, ask_bench_answers(ASK_CLOSE_SET_DEVICE, "{\"device\":\"1\",\"label\":\"gate-b-long-name\"}", &taken,
                                  "gate-b-long-name"));
}

static void t_a_stored_serial_past_its_room_is_cut(ctest_t *test) {
    books_answered fixed;
    books_fiscal_device_set *bar = &ask_bench_world().fiscal->devices[0];
    CHECK(test, world(2));
    bar = &ask_bench_world().fiscal->devices[0];
    memcpy(bar->serial, "QB00001700000000", 16);
    bar->serial_len = UINT8_MAX;
    bar->memory_len = UINT8_MAX;
    memset(&fixed, 0, sizeof fixed);
    fixed.outcome = BOOKS_OUTCOME_REFUSED;
    fixed.reason = BOOKS_FISCAL_REJECT_FIXED;
    fixed.device = 1;
    CHECK(test, ask_bench_answers(ASK_CLOSE_SET_DEVICE, "{\"device\":\"1\",\"label\":\"bar-z\",\"serial\":\"QB000017\"}",
                                  &fixed, NULL));
    books_monthend_set_device request = ask_bench_change_of(1, BOOKS_DEVICE_GIVEN_LABEL);
    memcpy(request.label, "bar-z", 5);
    request.label_len = 5;
    memcpy(request.serial, "QB00001700000000", 16);
    request.serial_len = 16;
    ask_bench_record record = {.fixed = &request, .fixed_bytes = sizeof request};
    CHECK(test, ask_bench_sends(ASK_CLOSE_SET_DEVICE, "{\"device\":\"1\",\"label\":\"bar-z\",\"serial\":\"QB00001700000000\"}",
                                BOOKS_MONTHEND_SET_DEVICE, &record));
}

CTEST_SUITE("ask_close_stored", {"counts_past_the_caps_are_read_as_full", t_counts_past_the_caps_are_read_as_full},
            {"counts_below_an_id_refuse_it", t_counts_below_an_id_refuse_it},
            {"a_closed_month_is_found_in_any_table", t_a_closed_month_is_found_in_any_table},
            {"a_stored_label_past_its_room_is_cut", t_a_stored_label_past_its_room_is_cut},
            {"a_stored_serial_past_its_room_is_cut", t_a_stored_serial_past_its_room_is_cut})
