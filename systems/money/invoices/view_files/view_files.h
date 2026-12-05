#ifndef SYSTEMS_MONEY_INVOICES_VIEW_FILES_VIEW_FILES_H
#define SYSTEMS_MONEY_INVOICES_VIEW_FILES_VIEW_FILES_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"

enum { VIEW_FILES_SHAPE_HEAD = 1, VIEW_FILES_SHAPE_LINE = 2, VIEW_FILES_SHAPE_TEXT = 3 };

enum {
    VIEW_FILES_KEY_DATE = 1,
    VIEW_FILES_KEY_TIME = 2,
    VIEW_FILES_KEY_AMOUNT = 3,
    VIEW_FILES_KEY_COUNT = 4,
    VIEW_FILES_KEY_NAME = 5,
    VIEW_FILES_KEY_ID = 6,
    VIEW_FILES_KEY_TEXT = 7,
    VIEW_FILES_KEY_CODE = 8,
    VIEW_FILES_KEY_HASH = 9,
    VIEW_FILES_KEY_SIZE = 10
};

enum { VIEW_FILES_TOOL_SUBMIT_FILE = 0, VIEW_FILES_TOOL_LIST_FILES = 1, VIEW_FILES_TOOL_SUBMIT_READING = 2 };

enum {
    VIEW_FILES_TEXT_BUDGET = 24000,
    VIEW_FILES_NOT_SHOWN_RESERVE = 128,
    VIEW_FILES_NEARLY_FULL_PERCENT = 10
};

_Static_assert(VIEW_FILES_TOOL_SUBMIT_READING + 1 < INVOICES_TOOLS, "the three file tools lead the tool rows of invoices_table");
_Static_assert(VIEW_FILES_NOT_SHOWN_RESERVE < VIEW_FILES_TEXT_BUDGET, "a page keeps room for lines");

extern const ev_module view_files_module;

#endif
