#include "tools/loggen/src/loggen_fill.h"

enum { SUBJECT_TWO_FIRST = 253, SUBJECT_TWO_LAST = 254, PAST_LINE = 16000, POOL_AMOUNT_ITEM_BYTES = 8 };

void loggen_fill_subject(loggen_t *gen, uint32_t index) {
    if (index == SUBJECT_TWO_FIRST || index == SUBJECT_TWO_LAST) {
        loggen_call(gen, LOGGEN_CALL_BOOKS_MATCH_TWO, loggen_with(FILL_SUBJECT_LINE, FILL_SUBJECT_LINE + 1u, 0));
    } else {
        loggen_call(gen, LOGGEN_CALL_BOOKS_MATCH_ONE, loggen_with(FILL_SUBJECT_LINE, 0, 0));
    }
}

static uint64_t pool_line(uint32_t match, uint32_t place) {
    return 1u + ((uint64_t)match * FILL_EACH_BATCH + place) % FILL_POOL_LINES;
}

void loggen_fill_pool(loggen_t *gen, uint32_t index) {
    loggen_call_head(gen, LOGGEN_CALL_BOOKS_MATCH_EACH, loggen_with(0, 0, 0));
    for (uint32_t place = 0; place < FILL_EACH_BATCH; place++) {
        loggen_text(gen, place == 0 ? "<a>" : ",<a>", loggen_with(pool_line(index, place), 0, 0));
    }
    loggen_put(gen, "],\"reason\":\"fee\",\"amounts\":{");
    for (uint32_t place = 0; place < FILL_EACH_BATCH; place++) {
        loggen_text(gen, "\"line:<a>\":0.01,", loggen_with(pool_line(index, place), 0, 0));
    }
    loggen_put(gen, "\"reason\":0.16}}\n");
}

void loggen_fill_each(loggen_t *gen, uint32_t index) {
    uint32_t first = index * FILL_EACH_BATCH;
    loggen_call_head(gen, LOGGEN_CALL_BOOKS_MATCH_EACH, loggen_with(0, 0, 0));
    for (uint32_t place = 0; place < FILL_EACH_BATCH && first + place < FILL_EACH_LINES; place++) {
        loggen_text(gen, place == 0 ? "<a>" : ",<a>", loggen_with(FILL_EACH_FIRST + first + place, 0, 0));
    }
    loggen_put(gen, "],\"each\":true,\"reason\":\"fee\"}\n");
}

void loggen_fill_past(loggen_t *gen, uint32_t index) {
    (void)index;
    loggen_call(gen, LOGGEN_CALL_BOOKS_MATCH_FULL, loggen_with(PAST_LINE, 0, 0));
}
