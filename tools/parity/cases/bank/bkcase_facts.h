#ifndef TOOLS_PARITY_CASES_BANK_BKCASE_FACTS_H
#define TOOLS_PARITY_CASES_BANK_BKCASE_FACTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/dlog/dlog.h"

typedef enum { BKCASE_FACTS_STORY = 1, BKCASE_FACTS_BARE = 2, BKCASE_FACTS_MANY = 3 } bkcase_facts_kind;

typedef struct bkcase_target {
    dlog_t log;
    uint32_t next_corr;
    uint32_t put_count;
} bkcase_target;

enum { BKCASE_MANY_PAYEES = 128 };

bool bkcase_facts_append(ports_kfs_t files, core_str_t name, bkcase_facts_kind kind);
bool bkcase_target_put(bkcase_target *target, uint16_t type, const void *payload, size_t size);
typedef struct bkcase_text_ref {
    uint16_t type;
    uint32_t owner;
    uint8_t field;
    const char *text;
} bkcase_text_ref;

bool bkcase_target_text(bkcase_target *target, const bkcase_text_ref *ref);
void bkcase_target_group(bkcase_target *target);
int64_t bkcase_local(const char *date, int32_t hour, int32_t minute);
bool bkcase_facts_card(bkcase_target *target);
bool bkcase_facts_bare(bkcase_target *target);
bool bkcase_facts_wallet(bkcase_target *target);
bool bkcase_facts_payees(bkcase_target *target, uint32_t count);
bool bkcase_facts_invoices(bkcase_target *target);

#endif
