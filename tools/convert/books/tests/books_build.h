#ifndef TOOLS_CONVERT_BOOKS_TESTS_BOOKS_BUILD_H
#define TOOLS_CONVERT_BOOKS_TESTS_BOOKS_BUILD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/convert/books/old/old_books.h"
#include "tools/convert/books/old/old_invoices.h"

enum { BUILD_STAMP = 1736600000, BUILD_PERSON = 7, BUILD_DAY = 20100, BUILD_NIGHT = 20100 };

typedef struct build_texts {
    const char *supplier;
    const char *number;
    const char *vat_no;
    const char *note;
    const char *eik;
    const char *bic;
    const char *iban;
} build_texts;

typedef struct build_slot {
    uint16_t type;
    uint32_t corr;
    uint32_t owner;
    uint8_t field;
} build_slot;

void build_text(const build_slot *slot, const char *text);
void build_base(void);
void build_file(uint32_t corr, uint32_t invoice, const char *path, const char *drive);
old_invoices_reading_t build_reading_of(uint32_t invoice, const build_texts *texts);
void build_reading(uint32_t corr, uint32_t invoice, const build_texts *texts);
void build_correction(uint32_t corr, uint32_t invoice, uint16_t fields, const build_texts *texts);
void build_mark(uint32_t corr, uint32_t invoice, const char *note);
void build_payment(uint32_t corr, uint32_t invoice, uint8_t paid_by, const char *note);
void build_line(uint32_t corr, uint32_t line, const build_texts *texts);
void build_member(uint32_t corr, uint32_t match, const char *note);
void build_dissolve(uint32_t corr, uint32_t match, const char *reason);

#endif
