#ifndef SYSTEMS_MONEY_BOOKS_PLANNER_PLANNER_H
#define SYSTEMS_MONEY_BOOKS_PLANNER_PLANNER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/monthend/monthend.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/books/rules/rules.h"

enum {
    PLANNER_APPLY_MAX = 200,
    PLANNER_KEPT_MAX = 224,
    PLANNER_STORED_MAX = RECON_SUBJECT_MATCHES_MAX,
    PLANNER_APPLY_LINE_BYTES = 18,
    PLANNER_NOTE_LINE_BYTES = 9,
    PLANNER_WORD_DIGITS = 8,
    PLANNER_EACH_MAX = 32,
    PLANNER_RECORDS_MAX = EV_MAX_MOST
};

enum {
    PLANNER_FAIL_NONE = 0,
    PLANNER_FAIL_CLOSED = 1,
    PLANNER_FAIL_HELD = 2,
    PLANNER_FAIL_VOIDED = 3,
    PLANNER_FAIL_UNUSABLE = 4,
    PLANNER_FAIL_CANCELLED = 5,
    PLANNER_FAIL_OVER = 6,
    PLANNER_FAIL_SIGN = 7,
    PLANNER_FAIL_SPAN = 8,
    PLANNER_FAIL_UNBALANCED = 9,
    PLANNER_FAIL_NIGHT = 10,
    PLANNER_FAIL_PAYEE = 11,
    PLANNER_FAIL_NOTE = 12,
    PLANNER_FAIL_NOTHING_TO_BALANCE = 13,
    PLANNER_FAIL_REJECTED = 14,
    PLANNER_FAIL_NOT_RECORDED = 15,
    PLANNER_FAIL_INCOMPLETE = 16,
    PLANNER_FAIL_IN_MATCH = 17,
    PLANNER_FAIL_ALREADY_VOIDED = 18,
    PLANNER_FAIL_DISSOLVED = 19,
    PLANNER_FAIL_SKIPPED = 31
};

enum {
    PLANNER_NOTE_NONE = 0,
    PLANNER_NOTE_BANK = 1,
    PLANNER_NOTE_CASH = 2,
    PLANNER_NOTE_PAID = 3,
    PLANNER_NOTE_WARNED = 4,
    PLANNER_NOTE_REMOVED = 5
};

enum {
    PLANNER_CODE_FEE = 0,
    PLANNER_CODE_CARD_INCOME = 1,
    PLANNER_CODE_COUNT_DIFFERENCE = 2,
    PLANNER_CODE_LINE = 3,
    PLANNER_CODE_CASH = 4,
    PLANNER_CODE_REQUEST = 5,
    PLANNER_CODE_LINKED = 6,
    PLANNER_CODE_NONE = 7
};

typedef struct planner_outcome {
    uint32_t match;
    uint32_t aux;
    uint8_t failure;
    uint8_t member;
    uint8_t note;
    uint8_t code;
} planner_outcome;

extern const ev_module planner_module;

uint8_t planner_code_of(const rules_candidate *candidate);
bool planner_item_word(const rules_item *item, uint32_t *word);
bool planner_item_of(const bankbook_book *book, uint32_t word, rules_item *item);
planner_outcome planner_outcome_of(uint32_t word);
uint32_t planner_apply_lines(core_str_t tail);
bool planner_apply_line(core_str_t tail, uint32_t index, uint32_t *item_word, uint32_t *outcome_word);
uint32_t planner_note_lines(core_str_t tail);
bool planner_note_line(core_str_t tail, uint32_t member, uint8_t *note, uint8_t *code);

#endif
