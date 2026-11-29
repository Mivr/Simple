/* lib/fmt/jutf8/jutf8.h: strict UTF-8 sequence check (json_utf8_seq_len) shared by jdom (parser) and jw (writer),
 * which must not depend on each other.
 * Level L3. Deps: none (std only). */
#ifndef LIB_FMT_JUTF8_JUTF8_H
#define LIB_FMT_JUTF8_JUTF8_H

#include <stddef.h>

/* Length (1..4) of the valid UTF-8 sequence starting at p[0], looking at no more than n bytes; 0 when the
 * sequence is malformed, truncated, overlong, a surrogate, or above U+10FFFF. p is non-NULL and n >= 1. */
size_t json_utf8_seq_len(const unsigned char *p, size_t n);

#endif
