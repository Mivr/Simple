#ifndef SYSTEMS_MONEY_BOOKS_RULES_TESTS_RULES_MODEL_H
#define SYSTEMS_MONEY_BOOKS_RULES_TESTS_RULES_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    MODEL_LINES = 12,
    MODEL_ENTRIES = 8,
    MODEL_INVOICES = 18,
    MODEL_REQUESTS = 4,
    MODEL_ACCOUNTS = 3,
    MODEL_DRAFT = 4,
    MODEL_KEPT = 4,
    MODEL_OLDEST = 16,
    MODEL_MEMBERS = 40,
    MODEL_LINKED = 31,
    MODEL_TEXTS = 6,
    MODEL_PARTIES = 3,
    MODEL_NUMBERS = 6,
    MODEL_IBAN_BAD = 255,
    MODEL_ITEMS = 12
};

typedef struct model_line {
    int64_t cents;
    int64_t allocated;
    int32_t day;
    int32_t value_day;
    uint16_t seq;
    uint8_t account;
    uint8_t kind;
    uint8_t voided;
    uint8_t aggregate;
    uint8_t unbalanced;
    uint8_t reference;
    uint8_t party;
} model_line;

typedef struct model_entry {
    int64_t allocated;
    int32_t night;
    int32_t amount;
    uint8_t outgoing;
    uint8_t kind;
    uint8_t category;
    uint8_t voided;
    uint8_t unbalanced;
} model_entry;

typedef struct model_invoice {
    int64_t allocated;
    int32_t gross;
    int32_t day;
    uint32_t link_ref;
    uint8_t kind;
    uint8_t number;
    uint8_t iban;
    uint8_t link;
} model_invoice;

typedef struct model_request {
    int64_t allocated;
    int64_t utc;
    int32_t amount;
    uint8_t status;
    uint8_t iban;
    uint8_t iban_len;
    uint8_t matched;
} model_request;

typedef struct model_drafted {
    int64_t cents;
    uint32_t ref;
    uint8_t kind;
} model_drafted;

typedef struct model_world {
    model_line lines[MODEL_LINES];
    model_entry entries[MODEL_ENTRIES];
    model_invoice invoices[MODEL_INVOICES];
    model_request requests[MODEL_REQUESTS];
    model_drafted draft[MODEL_DRAFT];
    uint8_t account_kind[MODEL_ACCOUNTS];
    uint32_t n_lines;
    uint32_t n_entries;
    uint32_t n_invoices;
    uint32_t n_requests;
    uint32_t n_draft;
    bool draft_used;
} model_world;

typedef struct model_candidate {
    int32_t night;
    uint32_t refs[MODEL_KEPT];
    uint8_t rule;
    uint8_t kind;
    uint8_t reason;
    uint8_t undocumented;
    uint8_t certain;
    uint8_t transit;
    uint8_t ref_count;
} model_candidate;

typedef struct model_item {
    model_candidate candidates[MODEL_KEPT];
    uint32_t item;
    uint32_t count;
    uint8_t source;
} model_item;

typedef struct model_range {
    int32_t from_day;
    int32_t to_day;
    uint8_t account;
    uint8_t source;
} model_range;

typedef struct model_plan {
    uint32_t refs[MODEL_MEMBERS];
    int64_t cents[MODEL_MEMBERS];
    uint8_t kinds[MODEL_MEMBERS];
    uint32_t count;
    bool fits;
} model_plan;

extern const char *const model_references[MODEL_TEXTS];
extern const char *const model_parties[MODEL_PARTIES];
extern const char *const model_numbers[MODEL_NUMBERS];

int64_t model_open(const model_world *world, uint8_t kind, uint32_t ref);
bool model_settled(const model_world *world, uint8_t kind, uint32_t ref);
uint32_t model_items(const model_world *world, const model_range *range, uint32_t *out);
bool rules_model_find(const model_world *world, model_item *item);
bool rules_model_add(int64_t left, int64_t right, int64_t *sum);
size_t model_linked(const model_world *world, uint8_t link, uint32_t ref, uint32_t *out);
bool model_invoice_open(const model_world *world, uint32_t invoice, int64_t *open);
int64_t model_gross(const model_invoice *invoice);
bool model_bank_rules(const model_world *world, model_item *item);
bool model_document_rules(const model_world *world, model_item *item);
bool model_cash_rules(const model_world *world, model_item *item);
void model_keep(model_item *item, const model_candidate *found, uint32_t *seen);
int32_t model_applied(const model_item *item);
void rules_model_plan_of(const model_world *world, const model_item *item, const model_candidate *chosen, model_plan *plan);
void model_tally(const model_world *world, const model_range *range, uint32_t *items, uint32_t *certain);

#endif
