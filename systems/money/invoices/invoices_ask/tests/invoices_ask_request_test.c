#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices_ask/tests/invoices_ask_bench.h"

enum { ARGS_CAP = 2048 };

static const char file_args[] =
    "{\"drive_file_id\":\"1Test0Fi1e0000000000000000000000A1\",\"path\":\"inbox/scan_test_0001.pdf\","
    "\"md5\":\"00112233445566778899aabbccddeeff\",\"size_bytes\":1234,\"mime_type\":\"application/pdf\"}";

static char arguments_made[ARGS_CAP];

static bool opened(void) {
    if (!ask_bench_start()) return false;
    ask_bench_invoices_held(3);
    ask_bench_entries_held(4);
    return true;
}

static const char *with_mime(const char *mime) {
    int written = snprintf(arguments_made, sizeof arguments_made,
                           "{\"drive_file_id\":\"D1\",\"path\":\"p\",\"md5\":\"ffeeddccbbaa99887766554433221100\","
                           "\"size_bytes\":1,\"mime_type\":\"%s\"}",
                           mime);
    return written > 0 && (size_t)written < sizeof arguments_made ? arguments_made : "{}";
}

static invoices_submit_file file_of(uint8_t mime) {
    invoices_submit_file request = {.size = 1, .mime = mime};
    for (uint32_t index = 0; index < INVOICES_CHECKSUM_BYTES; index++) {
        request.checksum[index] = (uint8_t)(0xFFu - index * 0x11u);
    }
    return request;
}

static void t_a_file_is_sent_with_its_texts(ctest_t *test) {
    invoices_submit_file request = {.size = 1234, .mime = INVOICES_MIME_PDF};
    for (uint32_t index = 0; index < INVOICES_CHECKSUM_BYTES; index++) request.checksum[index] = (uint8_t)(index * 0x11u);
    CHECK(test, opened());
    CHECK(test, ask_bench_sends_file(file_args, &request, "inbox/scan_test_0001.pdf", "1Test0Fi1e0000000000000000000000A1"));
    request.modified_utc = 4102444799;
    CHECK(test, ask_bench_sends_file("{\"drive_file_id\":\"1Test0Fi1e0000000000000000000000A1\",\"path\":"
                                     "\"inbox/scan_test_0001.pdf\",\"md5\":\"00112233445566778899AABBCCDDEEFF\","
                                     "\"size_bytes\":1234,\"mime_type\":\"application/pdf\",\"modified_utc_s\":4102444799}",
                                     &request, "inbox/scan_test_0001.pdf", "1Test0Fi1e0000000000000000000000A1"));
}

static void t_mime_types_map_to_kinds(ctest_t *test) {
    static const struct {
        const char *mime;
        uint8_t kind;
    } rows[] = {{"image/jpeg", 2},  {"Text/CSV; charset=utf-8", 3}, {"", 5}, {"text/plain", 4}, {" application/PDF ", 1},
                {"image/", 5},      {"IMAGE/png", 2}, {"application/vnd.oasis.opendocument.text", 4}, {"text/html", 5}};
    CHECK(test, opened());
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        invoices_submit_file request = file_of(rows[index].kind);
        CHECK(test, ask_bench_sends_file(with_mime(rows[index].mime), &request, "p", "D1"));
    }
}

static void t_a_long_cyrillic_path_travels_whole(ctest_t *test) {
    char path[256];
    invoices_submit_file request = file_of(INVOICES_MIME_PDF);
    int written = 0;
    CHECK(test, opened());
    for (size_t position = 0; position + 2u <= 254u; position += 2u) memcpy(path + position, "\xD1\x84", 2);
    path[254] = 'x';
    path[255] = 0;
    written = snprintf(arguments_made, sizeof arguments_made,
                       "{\"drive_file_id\":\"D1\",\"path\":\"%s\",\"md5\":\"ffeeddccbbaa99887766554433221100\","
                       "\"size_bytes\":1,\"mime_type\":\"application/pdf\"}",
                       path);
    CHECK(test, written > 0 && (size_t)written < sizeof arguments_made);
    CHECK(test, ask_bench_sends_file(arguments_made, &request, path, "D1"));
}

static void t_a_mime_type_of_255_bytes_is_taken_and_256_refused(ctest_t *test) {
    char mime[300];
    invoices_submit_file request = file_of(INVOICES_MIME_OTHER);
    CHECK(test, opened());
    memset(mime, 'm', 255);
    mime[255] = 0;
    CHECK(test, ask_bench_sends_file(with_mime(mime), &request, "p", "D1"));
    memset(mime, 'm', 256);
    mime[256] = 0;
    CHECK(test, invoices_ask_bench_refused(INVOICES_ASK_SUBMIT_FILE, with_mime(mime),
                                  "mime_type: give the MIME type as text, at most 255 bytes."));
}

static void t_the_waiting_list_carries_its_flag_and_offset(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, ask_bench_files_read("{}", 0, 0));
    CHECK(test, ask_bench_files_read("{\"include_unreadable\":true,\"offset\":8192}", 1, 8192));
    CHECK(test, ask_bench_files_read("{\"include_unreadable\":false,\"offset\":3}", 0, 3));
}

static void t_the_list_carries_its_filters(ctest_t *test) {
    invoices_answered_list answered = {.status = INVOICES_LIST_UNPAID};
    CHECK(test, opened());
    CHECK(test, ask_bench_list_read(INVOICES_ASK_LIST, "{}", &answered, NULL));
    answered = (invoices_answered_list){.status = INVOICES_LIST_PROBLEMS, .from_day = 20486, .to_day = 20486,
                                        .offset = 7};
    CHECK(test, ask_bench_list_read(INVOICES_ASK_LIST,
                                    "{\"status\":\"problems\",\"from_date\":\"2026-02-02\",\"to_date\":\"2026-02-02\","
                                    "\"supplier\":\" Example \",\"offset\":7}",
                                    &answered, " Example "));
    answered = (invoices_answered_list){.status = INVOICES_LIST_ALL, .to_day = 47481};
    CHECK(test, ask_bench_list_read(INVOICES_ASK_LIST, "{\"status\":\"all\",\"to_date\":\"2099-12-31\"}", &answered, NULL));
    answered = (invoices_answered_list){.status = INVOICES_LIST_PAID, .from_day = 10957};
    CHECK(test, ask_bench_list_read(INVOICES_ASK_LIST, "{\"status\":\"paid\",\"from_date\":\"2000-01-01\"}", &answered, NULL));
}

static void t_get_names_the_invoice_or_the_checksum(ctest_t *test) {
    invoices_answered_list answered = {.invoice = 3};
    CHECK(test, opened());
    CHECK(test, ask_bench_list_read(INVOICES_ASK_GET, "{\"invoice_id\":3}", &answered, NULL));
    answered = (invoices_answered_list){.invoice = 2, .by_md5 = 1};
    ask_bench_checksum_of(2, answered.checksum);
    CHECK(test, ask_bench_list_read(INVOICES_ASK_GET, "{\"md5\":\"0f1c293643505d6a7784919eabb8c5d2\"}", &answered, NULL));
    answered = (invoices_answered_list){.invoice = 0, .by_md5 = 1};
    for (uint32_t index = 0; index < INVOICES_CHECKSUM_BYTES; index++) answered.checksum[index] = 0xAB;
    CHECK(test, ask_bench_list_read(INVOICES_ASK_GET, "{\"md5\":\"ABABABABABABABABABABABABABABABAB\"}", &answered, NULL));
}

static void t_unlink_and_mark_name_their_invoice(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, ask_bench_sends_unlink("{\"invoice_id\":2}", 2));
    CHECK(test, ask_bench_sends_mark("{\"invoice_id\":3,\"reason\":\"a statement\"}", 3, "a statement"));
    CHECK(test, invoices_ask_bench_refused(INVOICES_ASK_MARK, "{\"invoice_id\":3,\"reason\":\"a\\tb\"}",
                                  "reason: give 1 to 160 bytes of text without line breaks."));
}

static void t_a_link_is_to_a_cash_entry_or_elsewhere(ctest_t *test) {
    invoices_link_payment cash = {.invoice = 1, .entry = 4, .paid_by = INVOICES_PAID_BY_LEDGER};
    invoices_link_payment elsewhere = {.invoice = 2, .paid_by = INVOICES_PAID_ELSEWHERE};
    CHECK(test, opened());
    CHECK(test, ask_bench_sends_link("{\"invoice_id\":1,\"cash_entry_id\":4}", &cash, NULL));
    CHECK(test, ask_bench_sends_link("{\"invoice_id\":2,\"paid_elsewhere\":\"by card at the till\"}", &elsewhere,
                                     "by card at the till"));
    CHECK(test, invoices_ask_bench_refused(INVOICES_ASK_LINK, "{\"invoice_id\":1,\"cash_entry_id\":5}",
                                  "cash_entry_id: no entry 5 in the cash ledger."));
}

CTEST_SUITE("invoices_ask_request",
            {"a_file_is_sent_with_its_texts", t_a_file_is_sent_with_its_texts},
            {"mime_types_map_to_kinds", t_mime_types_map_to_kinds},
            {"a_long_cyrillic_path_travels_whole", t_a_long_cyrillic_path_travels_whole},
            {"a_mime_type_of_255_bytes_is_taken_and_256_refused", t_a_mime_type_of_255_bytes_is_taken_and_256_refused},
            {"the_waiting_list_carries_its_flag_and_offset", t_the_waiting_list_carries_its_flag_and_offset},
            {"the_list_carries_its_filters", t_the_list_carries_its_filters},
            {"get_names_the_invoice_or_the_checksum", t_get_names_the_invoice_or_the_checksum},
            {"unlink_and_mark_name_their_invoice", t_unlink_and_mark_name_their_invoice},
            {"a_link_is_to_a_cash_entry_or_elsewhere", t_a_link_is_to_a_cash_entry_or_elsewhere})
