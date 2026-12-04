#include <string.h>

#include "systems/money/books/rules/src/rules_part.h"

bool rules_reads_whole(const rules_inputs *reads) {
    if (reads == NULL || reads->book == NULL || reads->matches == NULL) return false;
    return reads->ledger != NULL && reads->invoices != NULL && reads->bank != NULL;
}

const books_bankbook_line_set *rules_line(const rules_inputs *reads, uint32_t line) {
    return reads == NULL ? NULL : bankbook_line_of(reads->book, line);
}

const money_ledger_shared_record *rules_entry(const rules_inputs *reads, uint32_t entry) {
    return reads == NULL ? NULL : money_ledger_shared_entry(reads->ledger, entry);
}

uint32_t rules_lines_used(const rules_inputs *reads) {
    if (reads == NULL || reads->book == NULL) return 0;
    return reads->book->n_lines < BOOKS_LINES_MAX ? reads->book->n_lines : BOOKS_LINES_MAX;
}

uint32_t rules_entries_used(const rules_inputs *reads) {
    if (reads == NULL || reads->ledger == NULL) return 0;
    return reads->ledger->n_entries < LEDGER_SHARED_ENTRIES_CAP ? reads->ledger->n_entries : LEDGER_SHARED_ENTRIES_CAP;
}

bool rules_add_checked(int64_t left, int64_t right, int64_t *sum) {
    if ((right > 0 && left > INT64_MAX - right) || (right < 0 && left < INT64_MIN - right)) return false;
    *sum = left + right;
    return true;
}

bool rules_subtract_checked(int64_t left, int64_t right, int64_t *difference) {
    if ((right < 0 && left > INT64_MAX + right) || (right > 0 && left < INT64_MIN + right)) return false;
    *difference = left - right;
    return true;
}

int64_t rules_day_gap(int32_t first, int32_t second) {
    int64_t gap = (int64_t)first - (int64_t)second;
    return gap < 0 ? -gap : gap;
}

int32_t rules_day_before(int32_t day) {
    return day > INT32_MIN ? day - 1 : INT32_MIN;
}

rules_candidate rules_candidate_of(uint8_t rule, uint8_t kind) {
    rules_candidate made;
    memset(&made, 0, sizeof made);
    made.rule = rule;
    made.kind = kind;
    return made;
}

void rules_keep(rules_item *item, const rules_candidate *found, uint32_t *seen) {
    if (item->count < RULES_CANDIDATES_MAX) item->candidates[item->count++] = *found;
    if (*seen < UINT32_MAX) (*seen)++;
}

void rules_settle_certainty(rules_item *item, uint32_t seen) {
    for (uint32_t position = 0; position < item->count && position < RULES_CANDIDATES_MAX; position++) {
        item->candidates[position].certain = seen == 1u ? 1u : 0u;
    }
}
