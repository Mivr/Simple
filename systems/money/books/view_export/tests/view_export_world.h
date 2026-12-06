#ifndef SYSTEMS_MONEY_BOOKS_VIEW_EXPORT_TESTS_VIEW_EXPORT_WORLD_H
#define SYSTEMS_MONEY_BOOKS_VIEW_EXPORT_TESTS_VIEW_EXPORT_WORLD_H

#include "systems/money/books/view_export/tests/view_export_bench.h"

extern const char world_manifest[];
extern const char world_fiscal[];

bool world_november(void);
uint8_t world_line_kind(const char *name);
uint8_t world_ledger_kind(const char *name);
uint8_t world_category(const char *name);
const char *world_part(uint8_t part, uint32_t offset);

#endif
