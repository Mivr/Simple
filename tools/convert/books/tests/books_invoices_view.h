#ifndef TOOLS_CONVERT_BOOKS_TESTS_BOOKS_INVOICES_VIEW_H
#define TOOLS_CONVERT_BOOKS_TESTS_BOOKS_INVOICES_VIEW_H

#include <stdbool.h>
#include <stdint.h>

enum { VIEW_FIELDS = 8, VIEW_INVOICES = 48 };

typedef struct invoices_view {
    bool exists;
    uint8_t state;
    int64_t gross;
    int32_t date;
    int32_t due;
    int32_t found;
    uint32_t twin;
    uint16_t check;
    uint32_t problems;
    uint64_t iban;
    uint64_t texts[VIEW_FIELDS];
} invoices_view;

void old_invoices_load(const unsigned char *log, uint64_t size);
void old_invoices_view_of(uint32_t invoice, invoices_view *view);
void new_invoices_load(int count);
void new_invoices_view_of(uint32_t invoice, invoices_view *view);

#endif
