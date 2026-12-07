#ifndef TOOLS_LOGGEN_SRC_LOGGEN_WORDS_H
#define TOOLS_LOGGEN_SRC_LOGGEN_WORDS_H

#include <stdint.h>

enum { LOGGEN_WORD_COUNT = 16, LOGGEN_STATUS_COUNT = 5, LOGGEN_MANUAL_COUNT = 3, LOGGEN_ITEM_COUNT = 6, LOGGEN_CURRENCY_COUNT = 2 };

const char *loggen_word(uint64_t value);
const char *loggen_status(uint64_t value);
const char *loggen_manual_item(uint64_t value);
const char *loggen_computed_item(uint64_t value);
const char *loggen_currency(uint64_t value);

#endif
