#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/books/tests/books_digest.h"
#include "tools/convert/books/tests/books_fuzz_gen.h"
#include "tools/convert/books/tests/books_oldlog.h"
#include "tools/convert/books/tests/books_old_digest.h"
#include "tools/convert/books/tests/books_pinned.h"

static uint64_t chained_digest(digest_seen *seen) {
    digest_state chain;
    static uint8_t bytes[DIGEST_BYTES];
    digest_begin(&chain);
    memset(seen, 0, sizeof *seen);
    for (uint64_t seed = 1; seed <= DIGEST_SEEDS; seed++) {
        uint64_t size = 0;
        const unsigned char *log;
        fuzz_valid_bytes(seed, bytes, sizeof bytes);
        convert_books_kit_log_reset();
        digest_prelude();
        fuzz_generate(bytes, sizeof bytes);
        log = convert_books_kit_log_bytes(&size);
        digest_number(&chain, old_books_digest(log, size, &fuzz_generated, seen));
    }
    return chain.value;
}

static void t_the_old_code_gives_the_pinned_digest(ctest_t *test) {
    digest_seen seen;
    CHECK_EQ_U64(test, chained_digest(&seen), pinned_books_digest);
    CHECK_EQ_U64(test, seen.lines, pinned_books_seen.lines);
    CHECK_EQ_U64(test, seen.matches, pinned_books_seen.matches);
    CHECK_EQ_U64(test, seen.notes, pinned_books_seen.notes);
    CHECK_EQ_U64(test, seen.texts, pinned_books_seen.texts);
    CHECK_EQ_U64(test, seen.months, pinned_books_seen.months);
    CHECK_EQ_U64(test, seen.reports, pinned_books_seen.reports);
}

CTEST_SUITE("books_old_digest", {"the_old_code_gives_the_pinned_digest", t_the_old_code_gives_the_pinned_digest})
