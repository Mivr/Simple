#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invtool/tests/itfx.h"

enum { ARGS_CAP = 2048 };

static const char file_args[] =
    "{\"drive_file_id\":\"1Test0Fi1e0000000000000000000000A1\",\"path\":\"inbox/scan_test_0001.pdf\","
    "\"md5\":\"00112233445566778899aabbccddeeff\",\"size_bytes\":1234,\"mime_type\":\"application/pdf\"}";

static char g_args[ARGS_CAP];

static bool opened(void) {
    return itfx_open(itfx_local("2026-12-03", 10, 17));
}

static const char *with_mime(const char *mime) {
    int written = snprintf(g_args, sizeof g_args,
                           "{\"drive_file_id\":\"D1\",\"path\":\"p\",\"md5\":\"ffeeddccbbaa99887766554433221100\","
                           "\"size_bytes\":1,\"mime_type\":\"%s\"}",
                           mime);
    return written > 0 && (size_t)written < sizeof g_args ? g_args : "{}";
}

static void t_a_known_checksum_adds_nothing_and_submits_nothing(ctest_t *test) {
    uint32_t submits;
    CHECK(test, opened());
    CHECK(test, itfx_starts(itfx_ok("submit_invoice_file", file_args), "Added invoice 1: waiting to be read.\n"));
    CHECK_EQ_U64(test, itfx_submits(), 3);
    submits = itfx_submits();
    CHECK(test, itfx_starts(itfx_ok("submit_invoice_file", file_args),
                         "Already known: invoice 1 has the same content; nothing added.\ninvoice 1 | found"));
    CHECK_EQ_U64(test, itfx_lines(itfx_ok("submit_invoice_file", file_args)), 2);
    CHECK_EQ_U64(test, itfx_submits(), submits);
    CHECK_EQ_U64(test, itfx_ctx()->invoices->n_records, 1);
}

static void t_a_refused_part_is_completed_by_the_same_call_again(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    itfx_refuse_part(1, INVOICES_REJECT_TEXT_ORDER);
    text = itfx_ok("submit_invoice_file", file_args);
    CHECK_EQ_STR(test, itfx_line(text, 1),
                 "invoice 1 | found 2026-12-03 10:17 | waiting to be read | pdf | 1234 bytes | md5 "
                 "00112233445566778899aabbccddeeff | Drive file (incomplete) | (incomplete)");
    CHECK_EQ_STR(test, itfx_line(text, 2),
                 "Warning: the path or Drive file id was not recorded completely; submit the file again to complete "
                 "it.");
    CHECK_EQ_U64(test, itfx_submits(), 2);
    itfx_refuse_part(0, 0);
    text = itfx_ok("submit_invoice_file", file_args);
    CHECK_EQ_STR(test, itfx_line(text, 0), "Already known: invoice 1 has the same content; nothing added.");
    CHECK_EQ_STR(test, itfx_line(text, 1),
                 "invoice 1 | found 2026-12-03 10:17 | waiting to be read | pdf | 1234 bytes | md5 "
                 "00112233445566778899aabbccddeeff | Drive file 1Test0Fi1e0000000000000000000000A1 | "
                 "inbox/scan_test_0001.pdf");
    CHECK_EQ_U64(test, itfx_lines(text), 2);
}

static void t_each_refusal_has_its_text(ctest_t *test) {
    CHECK(test, opened());
    itfx_forge_rejection(INVOICES_ADD_FILE, INVOICES_REJECT_FULL);
    CHECK_EQ_STR(test, itfx_error("submit_invoice_file", file_args),
                 "Refused: the invoice list is full (8192 files); nothing changed.\n");
    itfx_forge_rejection(INVOICES_ADD_FILE, INVOICES_REJECT_TEXTS_FULL);
    CHECK_EQ_STR(test, itfx_error("submit_invoice_file", file_args),
                 "Refused: the invoice text space is full; nothing changed.\n");
    itfx_forge_rejection(INVOICES_ADD_FILE, INVOICES_REJECT_BAD_FIELD);
    CHECK_EQ_STR(test, itfx_error("submit_invoice_file", file_args),
                 "Refused: the file is not valid (reason 1); nothing changed.\n");
    itfx_forge_rejection(0, 0);
    itfx_fail_submit(1);
    CHECK_EQ_STR(test, itfx_error("submit_invoice_file", file_args), "Not recorded: the change could not be "
                                                                     "recorded.\n");
    itfx_forge_silence(INVOICES_ADD_FILE);
    CHECK_EQ_STR(test, itfx_error("submit_invoice_file", file_args), "Not recorded: the change could not be "
                                                                     "recorded.\n");
    CHECK_EQ_U64(test, itfx_ctx()->invoices->n_records, 0);
}

static void t_the_real_reactor_refuses_a_call_without_a_time(ctest_t *test) {
    CHECK(test, opened());
    itfx_set_now(0);
    CHECK_EQ_STR(test, itfx_error("submit_invoice_file", file_args),
                 "Refused: the file is not valid (reason 1); nothing changed.\n");
}

static void t_mime_types_map_to_kinds(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, strstr(itfx_ok("submit_invoice_file", with_mime("image/jpeg")), "| image |") != NULL);
    CHECK(test, opened());
    CHECK(test, strstr(itfx_ok("submit_invoice_file", with_mime("Text/CSV; charset=utf-8")), "| sheet |") != NULL);
    CHECK(test, opened());
    CHECK(test, strstr(itfx_ok("submit_invoice_file", with_mime("")), "| other |") != NULL);
    CHECK(test, opened());
    CHECK(test, strstr(itfx_ok("submit_invoice_file", with_mime("text/plain")), "| document |") != NULL);
}

static void t_a_long_cyrillic_path_travels_in_parts(ctest_t *test) {
    char path[256];
    size_t position;
    int written;
    CHECK(test, opened());
    for (position = 0; position + 2u <= 254u; position += 2u) memcpy(path + position, "ф", 2);
    path[254] = 'x';
    path[255] = 0;
    written = snprintf(g_args, sizeof g_args,
                       "{\"drive_file_id\":\"D1\",\"path\":\"%s\",\"md5\":\"ffeeddccbbaa99887766554433221100\","
                       "\"size_bytes\":1,\"mime_type\":\"application/pdf\"}",
                       path);
    CHECK(test, written > 0 && (size_t)written < sizeof g_args);
    CHECK(test, strstr(itfx_ok("submit_invoice_file", g_args), path) != NULL);
    CHECK_EQ_U64(test, itfx_submits(), 1u + 5u + 1u);
}

static void t_a_new_copy_of_a_known_file_is_named(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    CHECK(test, itfx_starts(itfx_ok("submit_invoice_file", file_args), "Added"));
    text = itfx_ok("submit_invoice_file",
                   "{\"drive_file_id\":\"Other_Copy-2\",\"path\":\"2026/12/a.pdf\",\"md5\":"
                   "\"00112233445566778899AABBCCDDEEFF\",\"size_bytes\":9,\"mime_type\":\"image/png\"}");
    CHECK_EQ_STR(test, itfx_line(text, 2), "This copy (Drive file Other_Copy-2, 2026/12/a.pdf) is not recorded.");
}

CTEST_SUITE("invtool_file",
            {"a_known_checksum_adds_nothing_and_submits_nothing", t_a_known_checksum_adds_nothing_and_submits_nothing},
            {"a_refused_part_is_completed_by_the_same_call_again",
             t_a_refused_part_is_completed_by_the_same_call_again},
            {"each_refusal_has_its_text", t_each_refusal_has_its_text},
            {"the_real_reactor_refuses_a_call_without_a_time", t_the_real_reactor_refuses_a_call_without_a_time},
            {"mime_types_map_to_kinds", t_mime_types_map_to_kinds},
            {"a_long_cyrillic_path_travels_in_parts", t_a_long_cyrillic_path_travels_in_parts},
            {"a_new_copy_of_a_known_file_is_named", t_a_new_copy_of_a_known_file_is_named})
