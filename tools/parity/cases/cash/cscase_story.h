#ifndef TOOLS_PARITY_CASES_CASH_CSCASE_STORY_H
#define TOOLS_PARITY_CASES_CASH_CSCASE_STORY_H

#include <stddef.h>
#include <stdint.h>

enum { CSCASE_STORY_PIECES = 9 };

typedef struct cscase_story_when {
    const char *night;
    int32_t seconds;
} cscase_story_when;

typedef struct cscase_story_entry {
    cscase_story_when when;
    uint32_t person;
    int32_t amount_cents;
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
    uint8_t flags;
    uint32_t import_key;
    const char *counterparty;
    const char *note;
} cscase_story_entry;

typedef struct cscase_story_count {
    cscase_story_when when;
    uint32_t person;
    int32_t counted_cents;
    int64_t book_cents;
    int32_t coins_cents;
    uint32_t correction_entry;
    uint16_t pieces[CSCASE_STORY_PIECES];
    uint8_t flags;
    uint32_t import_key;
    const char *note;
} cscase_story_count;

typedef struct cscase_story_void {
    uint32_t entry;
    uint32_t person;
    cscase_story_when when;
    uint16_t number;
    const char *reason;
} cscase_story_void;

typedef struct cscase_story_receipt {
    uint32_t number;
    cscase_story_when when;
    int32_t cash_cents;
    int32_t card_cents;
    int32_t other_cents;
    int32_t tip_cents;
    uint8_t reg;
    uint8_t status;
    uint8_t kind;
} cscase_story_receipt;

typedef struct cscase_story_totals {
    const char *night;
    int64_t bar_cents;
    int64_t door_cents;
} cscase_story_totals;

extern const cscase_story_entry cscase_story_entries[];
extern const size_t cscase_story_entry_count;
extern const cscase_story_count cscase_story_counts[];
extern const size_t cscase_story_count_count;
extern const cscase_story_void cscase_story_voids[];
extern const size_t cscase_story_void_count;
extern const cscase_story_receipt cscase_story_receipts[];
extern const size_t cscase_story_receipt_count;
extern const cscase_story_totals cscase_story_night_totals[];
extern const size_t cscase_story_night_totals_count;
extern const char *const cscase_story_taken_night;
extern const int32_t cscase_story_taken_seconds;

#endif
