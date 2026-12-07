#ifndef LIB_VIEW_DECLARE_SRC_DECLARE_INTERNAL_H
#define LIB_VIEW_DECLARE_SRC_DECLARE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/view/declare/declare.h"

enum { DECLARE_HEADER_BYTES = 16, DECLARE_TEXTS = 5, DECLARE_LENGTH_BYTES = 2 };

enum { DECLARE_ORDER_AT = 10, DECLARE_ANNOTATIONS_AT = 12, DECLARE_DIRECTORY_AT = 13, DECLARE_VERBS_AT = 14,
       DECLARE_SERVE_AT = 15 };

enum { DECLARE_HAS_ORDER = 1, DECLARE_HAS_ANNOTATIONS = 2, DECLARE_HAS_DIRECTORY = 4, DECLARE_HAS_VERBS = 8,
       DECLARE_HAS_SERVE = 16 };

enum { DECLARE_WRITE_FLAGS = DECLARE_DESTRUCTIVE | DECLARE_IDEMPOTENT, DECLARE_DIRECTORY_ALL = 1 };

typedef struct declare_kind {
    uint8_t text_count;
    uint8_t fields;
    uint16_t caps[DECLARE_TEXTS];
} declare_kind;

typedef struct declare_gathered {
    const char *texts[DECLARE_TEXTS];
    declare_view view;
    bool reserved_clear;
} declare_gathered;

const declare_kind *declare_kind_of(uint8_t row_kind);
uint16_t declare_row_count(const declare_table *table, uint8_t row_kind);
bool declare_gather(const declare_table *table, declare_ref ref, declare_gathered *gathered);
declare_problem declare_prepare(const declare_table *table, declare_ref ref, declare_view *view);
uint32_t declare_view_bytes(const declare_view *view);
bool declare_text_valid(const char *text, size_t length);
bool declare_fields_allowed(const declare_kind *kind, const declare_view *view);

#endif
