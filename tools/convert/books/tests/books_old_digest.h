#ifndef TOOLS_CONVERT_BOOKS_TESTS_BOOKS_OLD_DIGEST_H
#define TOOLS_CONVERT_BOOKS_TESTS_BOOKS_OLD_DIGEST_H

#include <stdint.h>

#include "tools/convert/books/tests/books_digest.h"
#include "tools/convert/books/tests/books_fuzz_gen.h"

uint64_t old_books_digest(const unsigned char *log, uint64_t size, const fuzz_model *model, digest_seen *seen);

#endif
