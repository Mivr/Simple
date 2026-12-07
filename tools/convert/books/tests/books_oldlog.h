#ifndef TOOLS_CONVERT_BOOKS_TESTS_BOOKS_OLDLOG_H
#define TOOLS_CONVERT_BOOKS_TESTS_BOOKS_OLDLOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { KIT_VERSION = 1 };

typedef struct kit_old {
    uint16_t type;
    uint8_t version;
    uint32_t corr;
    const void *payload;
    uint32_t bytes;
} kit_old;

typedef struct kit_text {
    uint16_t type;
    uint32_t corr;
    uint32_t owner;
    uint8_t field;
    const char *text;
    uint32_t parts;
} kit_text;

void convert_books_kit_log_reset(void);
const unsigned char *convert_books_kit_log_bytes(uint64_t *size);
void convert_books_kit_log_raw(const kit_old *old);
void convert_books_kit_log(uint16_t type, uint32_t corr, const void *payload, uint32_t bytes);
uint32_t convert_books_kit_log_called(uint32_t person, int64_t now);
uint32_t convert_books_kit_log_text(const kit_text *text);

#endif
