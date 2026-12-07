#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/books/tests/books_digest.h"
#include "tools/convert/books/tests/books_fuzz_gen.h"
#include "tools/convert/books/tests/books_invoices_view.h"
#include "tools/convert/books/tests/books_kit.h"

static uint32_t views_differ(uint32_t invoice, uint32_t *present) {
    static invoices_view old;
    static invoices_view current;
    old_invoices_view_of(invoice, &old);
    new_invoices_view_of(invoice, &current);
    if (!old.exists && !current.exists) return 0;
    *present += 1u;
    return memcmp(&old, &current, sizeof old) != 0 ? 1u : 0u;
}

static uint32_t compare_seed(const unsigned char *log, uint64_t size, int count, uint32_t *present) {
    uint32_t differ = 0;
    old_invoices_load(log, size);
    new_invoices_load(count);
    for (uint32_t invoice = 1; invoice <= VIEW_INVOICES; invoice++) differ += views_differ(invoice, present);
    return differ;
}

static uint32_t one_seed(uint64_t seed, uint32_t *present) {
    static uint8_t bytes[DIGEST_BYTES];
    convert_report report;
    uint64_t size = 0;
    const unsigned char *log;
    fuzz_valid_bytes(seed, bytes, sizeof bytes);
    if (!convert_books_kit_reset()) return 0;
    fuzz_generate(bytes, sizeof bytes);
    log = convert_books_kit_log_bytes(&size);
    if (kit_direct_convert(&report) != CONVERT_OK) return 0;
    return compare_seed(log, size, kit_direct_read(), present);
}

static void t_the_old_and_new_invoices_agree(ctest_t *test) {
    uint32_t differ = 0, present = 0;
    for (uint64_t seed = 1; seed <= DIGEST_SEEDS; seed++) differ += one_seed(seed, &present);
    CHECK_EQ_U64(test, differ, 0);
    CHECK_EQ_U64(test, present > 0 ? 1u : 0u, 1u);
}

CTEST_SUITE("books_invoices_direct", {"the_old_and_new_invoices_agree", t_the_old_and_new_invoices_agree})
