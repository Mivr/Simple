#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/books/tests/books_digest.h"
#include "tools/convert/books/tests/books_fuzz_gen.h"
#include "tools/convert/books/tests/books_kit.h"
#include "tools/convert/books/tests/books_new_digest.h"
#include "tools/convert/books/tests/books_pinned.h"

static uint64_t chained_digest(digest_seen *seen, uint32_t *converted) {
    digest_state chain;
    static uint8_t bytes[DIGEST_BYTES];
    digest_begin(&chain);
    memset(seen, 0, sizeof *seen);
    for (uint64_t seed = 1; seed <= DIGEST_SEEDS; seed++) {
        convert_report report;
        int count;
        fuzz_valid_bytes(seed, bytes, sizeof bytes);
        if (!convert_books_kit_reset()) return 0;
        digest_prelude();
        fuzz_generate(bytes, sizeof bytes);
        if (kit_direct_convert(&report) != CONVERT_OK) continue;
        count = kit_direct_read();
        if (count < 0) continue;
        (*converted)++;
        digest_number(&chain, new_books_digest(count, &fuzz_generated, seen));
    }
    return chain.value;
}

static void t_the_new_code_gives_the_pinned_digest(ctest_t *test) {
    digest_seen seen;
    uint32_t converted = 0;
    CHECK_EQ_U64(test, chained_digest(&seen, &converted), pinned_books_digest);
    CHECK_EQ_U64(test, converted, DIGEST_SEEDS);
    CHECK_EQ_U64(test, seen.lines, pinned_books_seen.lines);
    CHECK_EQ_U64(test, seen.matches, pinned_books_seen.matches);
    CHECK_EQ_U64(test, seen.notes, pinned_books_seen.notes);
    CHECK_EQ_U64(test, seen.texts, pinned_books_seen.texts);
    CHECK_EQ_U64(test, seen.months, pinned_books_seen.months);
    CHECK_EQ_U64(test, seen.reports, pinned_books_seen.reports);
}

CTEST_SUITE("books_new_digest", {"the_new_code_gives_the_pinned_digest", t_the_new_code_gives_the_pinned_digest})
