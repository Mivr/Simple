#ifndef TOOLS_CONVERT_BOOKS_TESTS_BOOKS_DIGEST_H
#define TOOLS_CONVERT_BOOKS_TESTS_BOOKS_DIGEST_H

#include <stddef.h>
#include <stdint.h>

#include "tools/convert/books/tests/books_fuzz_gen.h"

enum { DIGEST_SEEDS = 120, DIGEST_BYTES = FUZZ_OPS * FUZZ_CHUNK, DIGEST_START = 1469598103 };

typedef struct digest_seen {
    uint32_t lines;
    uint32_t matches;
    uint32_t notes;
    uint32_t texts;
    uint32_t months;
    uint32_t reports;
} digest_seen;

typedef struct digest_state {
    uint64_t value;
    digest_seen seen;
} digest_state;

typedef struct digest_line {
    int64_t amount;
    int64_t balance;
    uint32_t name_bytes;
    uint32_t reference_bytes;
    uint32_t party_bytes;
} digest_line;

typedef struct digest_match {
    uint32_t members;
    uint32_t flags;
    int64_t sum;
    int64_t first_amount;
    uint32_t note_bytes;
    uint32_t reason_bytes;
} digest_match;

typedef struct digest_month {
    int64_t figures[7];
    uint32_t closes;
    uint32_t state;
} digest_month;

typedef struct digest_report {
    int64_t amounts[5];
    uint32_t present;
} digest_report;

void digest_prelude(void);
void digest_sum(digest_seen *total, const digest_seen *part);
void digest_begin(digest_state *state);
void digest_number(digest_state *state, uint64_t value);
void digest_text(digest_state *state, const char *bytes, size_t length);
void digest_line_add(digest_state *state, const digest_line *line);
void digest_match_add(digest_state *state, const digest_match *match);
void digest_month_add(digest_state *state, const digest_month *month);
void digest_report_add(digest_state *state, const digest_report *report);

#endif
