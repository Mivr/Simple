#ifndef SYSTEMS_MONEY_BOOKS_RECON_TESTS_RECON_MODEL_H
#define SYSTEMS_MONEY_BOOKS_RECON_TESTS_RECON_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/recon/tests/recon_fuzz.h"

enum {
    MODEL_MATCHES = 64,
    MODEL_MEMBERS = 64,
    MODEL_SUBJECTS = 64,
    MODEL_PENDING = 64,
    MODEL_TEXT_MAX = 160,
    MODEL_MATCH_MEMBERS = 32,
    MODEL_POOL_BYTES = 524288,
    MODEL_VALID = 0,
    MODEL_TEXT_EMPTY = 0,
    MODEL_TEXT_STORED = 1,
    MODEL_TEXT_MISSING = 2
};

typedef struct model_match {
    int64_t sum;
    int32_t month;
    uint32_t members;
    uint32_t person;
    uint32_t dissolved_by;
    bool dissolved;
    uint8_t text_state[2];
    uint8_t text_length[2];
    char text[2][MODEL_TEXT_MAX];
} model_match;

typedef struct model_member {
    uint32_t match;
    uint32_t ref;
    int32_t night;
    uint32_t payee;
    uint32_t person;
    int64_t amount;
    uint8_t kind;
    uint8_t reason;
    uint8_t undocumented;
    uint8_t note_len;
} model_member;

typedef struct model_subject {
    uint32_t ref;
    uint8_t kind;
    int64_t sum;
} model_subject;

typedef struct model_book {
    model_match matches[MODEL_MATCHES];
    model_member members[MODEL_MEMBERS];
    model_subject subjects[MODEL_SUBJECTS];
    uint32_t n_matches;
    uint32_t n_members;
    uint32_t n_subjects;
    uint32_t pool_used;
    uint32_t n_rejected;
    uint32_t n_refused;
} model_book;

typedef struct model_step {
    model_member members[MODEL_PENDING];
    uint32_t count;
    uint32_t opened;
} model_step;

typedef struct model_view {
    const model_book *book;
    const model_step *step;
    int32_t closed[FUZZ_CLOSED_MAX];
    uint32_t closed_count;
} model_view;

typedef struct model_text {
    const char *bytes;
    uint32_t length;
} model_text;

void recon_model_reset(model_book *book, uint32_t pool_used);
bool model_fold_member(model_book *book, const books_recon_member_added *member, model_text tail);
bool model_fold_dissolved(model_book *book, const books_recon_dissolved *dissolved, model_text tail);
bool model_fold_text(model_book *book, const books_recon_text_set *text_set, model_text tail);
void recon_model_fold_rejected(model_book *book);

const model_match *model_match_of(const model_book *book, uint32_t match);
int64_t model_allocated(const model_book *book, uint8_t kind, uint32_t ref);
uint32_t model_unbalanced(const model_book *book, uint8_t kind, uint32_t ref);
uint32_t model_month_unbalanced(const model_book *book, int32_t month);
bool recon_model_same(const model_member *held, const books_recon_member_added *member);
int64_t model_add_saturated(int64_t base, int64_t amount);
bool model_add_checked(int64_t base, int64_t amount, int64_t *sum);

uint8_t model_check_member(const model_view *view, const fuzz_input *input, books_recon_member_added *fact);
uint8_t model_check_dissolve(const model_view *view, const fuzz_input *input);
bool model_step_add(model_step *step, const model_book *book, const books_recon_member_added *fact);

#endif
