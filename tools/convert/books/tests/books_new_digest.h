#ifndef TOOLS_CONVERT_BOOKS_TESTS_BOOKS_NEW_DIGEST_H
#define TOOLS_CONVERT_BOOKS_TESTS_BOOKS_NEW_DIGEST_H

#include <stdint.h>

#include "tools/convert/books/tests/books_digest.h"
#include "tools/convert/books/tests/books_fuzz_gen.h"

uint64_t new_books_digest(int count, const fuzz_model *model, digest_seen *seen);

#endif
