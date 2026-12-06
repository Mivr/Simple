#include "systems/money/books/rules/src/rules_part.h"

enum { RULES_COMBINATION_MIN = 2 };

bool rules_invoice_open(const rules_inputs *reads, uint32_t invoice, int64_t *open) {
    const money_invoices_record *record = money_invoices_record_of(reads->invoices, invoice);
    int64_t gross = money_invoices_gross_cents(reads->invoices, invoice);
    if (record == NULL || gross == 0 || money_invoices_state_of(reads->invoices, invoice) != INVOICES_READ) return false;
    if (record->kind == INVOICES_KIND_PROFORMA) return false;
    *open = rules_open(reads, BOOKS_MEMBER_INVOICE, invoice);
    return *open != 0 && (*open > 0) == (gross > 0);
}

size_t rules_linked(const rules_inputs *reads, uint32_t entry, uint32_t *out, size_t cap) {
    if (reads == NULL || reads->invoices == NULL) return 0;
    return money_invoices_of_ledger_entry(reads->invoices, entry, out, cap);
}

void rules_keep_oldest(const rules_inputs *reads, rules_oldest *oldest, uint32_t invoice) {
    int32_t day = money_invoices_date(reads->invoices, invoice);
    size_t place = oldest->count;
    if (place == RULES_IBAN_INVOICES_MAX && day >= oldest->days[place - 1u]) return;
    if (place == RULES_IBAN_INVOICES_MAX) place--;
    while (place > 0 && oldest->days[place - 1u] > day) {
        oldest->ids[place] = oldest->ids[place - 1u];
        oldest->days[place] = oldest->days[place - 1u];
        place--;
    }
    oldest->ids[place] = invoice;
    oldest->days[place] = day;
    if (oldest->count < RULES_IBAN_INVOICES_MAX) oldest->count++;
}

typedef struct rules_picks {
    size_t picks[RULES_CANDIDATES_MAX];
    size_t size;
    int64_t target;
} rules_picks;

static bool rules_next_combination(rules_picks *chosen, size_t count) {
    size_t position = chosen->size;
    while (position > 0) {
        position--;
        if (chosen->picks[position] >= count - chosen->size + position) continue;
        chosen->picks[position]++;
        for (size_t after = position + 1u; after < chosen->size; after++) {
            chosen->picks[after] = chosen->picks[after - 1u] + 1u;
        }
        return true;
    }
    return false;
}

static bool rules_sums_to(const rules_inputs *reads, const rules_oldest *oldest, const rules_picks *chosen) {
    int64_t sum = 0, open = 0;
    for (size_t position = 0; position < chosen->size; position++) {
        if (!rules_invoice_open(reads, oldest->ids[chosen->picks[position]], &open)) return false;
        if (!rules_add_checked(sum, open, &sum)) return false;
    }
    return sum == chosen->target;
}

static void rules_first_picks(rules_picks *chosen, size_t size) {
    chosen->size = size;
    for (size_t position = 0; position < size; position++) chosen->picks[position] = position;
}

bool rules_combination(const rules_inputs *reads, const rules_oldest *oldest, int64_t target, rules_candidate *found) {
    rules_picks chosen = {.size = 0, .target = target};
    for (size_t size = RULES_COMBINATION_MIN; size <= RULES_CANDIDATES_MAX && size <= oldest->count; size++) {
        rules_first_picks(&chosen, size);
        do {
            if (!rules_sums_to(reads, oldest, &chosen)) continue;
            for (size_t position = 0; position < size; position++) found->refs[position] = oldest->ids[chosen.picks[position]];
            found->ref_count = (uint8_t)size;
            return true;
        } while (rules_next_combination(&chosen, oldest->count));
    }
    return false;
}
