#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/src/evcat_internal.h"

enum { FIRST_LINE = 1, FIRST_TOKENS = 4, ENTRY_TOKENS = 3, RANGE_TOKENS = 5, HEAD_TOKENS = 3 };

typedef struct lock_walk {
    const ev_catalog *catalog;
    evcat_lock_report *report;
    uint32_t next_entry;
    uint32_t next_range;
    uint16_t current;
    bool head_seen;
} lock_walk;

static evcat_lock_rc lock_fail(lock_walk *walk, evcat_lock_rc result, uint16_t entry, const evcat_line *expected) {
    walk->report->result = result;
    walk->report->entry = entry;
    walk->report->expected[0] = '\0';
    if (expected != NULL && expected->fits) memcpy(walk->report->expected, expected->text, expected->used + 1);
    return result;
}

static bool scope_token(const evcat_token *token) {
    uint64_t scope = 0;
    return evcat_token_is(token, "library") || evcat_token_unsigned(token, UINT16_MAX, &scope);
}

static evcat_lock_rc first_line(lock_walk *walk, const uint8_t *bytes, size_t len) {
    evcat_tokens split;
    evcat_line expected;
    bool grammar = evcat_split_tokens(bytes, len, &split) && split.count == FIRST_TOKENS;
    grammar = grammar && evcat_token_is(&split.tokens[0], "lock") && evcat_token_is(&split.tokens[1], "1");
    grammar = grammar && evcat_token_name(&split.tokens[2]) && scope_token(&split.tokens[3]);
    if (!grammar) return lock_fail(walk, EVCAT_LOCK_SYNTAX, EVCAT_NO_INDEX, NULL);
    if (evcat_first_line(walk->catalog, &expected) && evcat_line_holds(&expected, bytes, len)) return EVCAT_LOCK_OK;
    return lock_fail(walk, EVCAT_LOCK_SCOPE, EVCAT_NO_INDEX, &expected);
}

static evcat_lock_rc ranges_done(lock_walk *walk) {
    evcat_line expected;
    const ev_entry *entry;
    if (walk->current == EVCAT_NO_INDEX) return EVCAT_LOCK_OK;
    entry = walk->catalog->entries[walk->current];
    if (walk->next_range >= evcat_range_count(entry)) return EVCAT_LOCK_OK;
    bool built = evcat_range_line(entry, walk->next_range, &expected);
    return lock_fail(walk, EVCAT_LOCK_RANGE_CHANGED, walk->current, built ? &expected : NULL);
}

static bool catalog_names(const ev_catalog *catalog, const evcat_token *token) {
    for (uint16_t index = 0; index < catalog->entry_count; index++) {
        if (evcat_token_names(token, catalog->entries[index]->name)) return true;
    }
    return false;
}

static evcat_lock_rc entry_identity(lock_walk *walk, const evcat_tokens *split, uint16_t index, const uint8_t *bytes) {
    const ev_entry *entry = walk->catalog->entries[index];
    evcat_line expected;
    if (!evcat_token_names(&split->tokens[1], entry->name)) {
        bool elsewhere = catalog_names(walk->catalog, &split->tokens[1]);
        return lock_fail(walk, elsewhere ? EVCAT_LOCK_ENTRY_REORDERED : EVCAT_LOCK_ENTRY_REMOVED, index, NULL);
    }
    size_t len = (size_t)(split->tokens[2].bytes + split->tokens[2].len - bytes);
    if (!evcat_entry_line(entry, index, &expected) || !evcat_line_holds(&expected, bytes, len)) {
        return lock_fail(walk, EVCAT_LOCK_ENTRY_CHANGED, index, &expected);
    }
    walk->next_entry++;
    walk->current = index;
    walk->next_range = 0;
    return EVCAT_LOCK_OK;
}

static evcat_lock_rc entry_line(lock_walk *walk, const evcat_tokens *split, const uint8_t *bytes) {
    uint64_t index = 0;
    evcat_lock_rc ranges_verdict;
    bool grammar = split->count == ENTRY_TOKENS && evcat_token_unsigned(&split->tokens[0], UINT32_MAX, &index);
    grammar = grammar && evcat_token_name(&split->tokens[1]) && evcat_token_hex(&split->tokens[2]);
    if (!grammar || index != walk->next_entry) return lock_fail(walk, EVCAT_LOCK_SYNTAX, EVCAT_NO_INDEX, NULL);
    ranges_verdict = ranges_done(walk);
    if (ranges_verdict != EVCAT_LOCK_OK) return ranges_verdict;
    if (index >= walk->catalog->entry_count) return lock_fail(walk, EVCAT_LOCK_ENTRY_REMOVED, (uint16_t)index, NULL);
    return entry_identity(walk, split, (uint16_t)index, bytes);
}

static evcat_lock_rc range_line(lock_walk *walk, const evcat_tokens *split, const uint8_t *bytes, size_t len) {
    evcat_line expected;
    const ev_entry *entry;
    bool part = evcat_token_is(&split->tokens[1], "field") || evcat_token_is(&split->tokens[1], "record");
    bool grammar = split->count == RANGE_TOKENS && part && evcat_token_name(&split->tokens[2]);
    grammar = grammar && evcat_token_signed(&split->tokens[3]) && evcat_token_signed(&split->tokens[4]);
    if (!grammar || walk->current == EVCAT_NO_INDEX) return lock_fail(walk, EVCAT_LOCK_SYNTAX, EVCAT_NO_INDEX, NULL);
    entry = walk->catalog->entries[walk->current];
    if (!evcat_range_line(entry, walk->next_range, &expected)) {
        return lock_fail(walk, EVCAT_LOCK_RANGE_CHANGED, walk->current, NULL);
    }
    if (!evcat_line_holds(&expected, bytes, len)) return lock_fail(walk, EVCAT_LOCK_RANGE_CHANGED, walk->current, &expected);
    walk->next_range++;
    return EVCAT_LOCK_OK;
}

static evcat_lock_rc head_line(lock_walk *walk, const evcat_tokens *split, const uint8_t *bytes, size_t len) {
    uint64_t count = 0;
    evcat_line expected;
    evcat_lock_rc ranges_verdict;
    bool grammar = split->count == HEAD_TOKENS && evcat_token_unsigned(&split->tokens[1], UINT16_MAX, &count);
    if (!grammar || !evcat_token_hex(&split->tokens[2])) return lock_fail(walk, EVCAT_LOCK_SYNTAX, EVCAT_NO_INDEX, NULL);
    ranges_verdict = ranges_done(walk);
    if (ranges_verdict != EVCAT_LOCK_OK) return ranges_verdict;
    if (walk->next_entry < walk->catalog->entry_count) {
        uint16_t missing = (uint16_t)walk->next_entry;
        bool built = evcat_entry_line(walk->catalog->entries[missing], missing, &expected);
        return lock_fail(walk, EVCAT_LOCK_STALE, missing, built ? &expected : NULL);
    }
    walk->head_seen = true;
    if (evcat_head_line(walk->catalog, walk->catalog->entry_count, &expected) && evcat_line_holds(&expected, bytes, len)) {
        return EVCAT_LOCK_OK;
    }
    return lock_fail(walk, EVCAT_LOCK_STALE, EVCAT_NO_INDEX, &expected);
}

static evcat_lock_rc body_line(lock_walk *walk, const uint8_t *bytes, size_t len) {
    evcat_tokens split;
    if (walk->head_seen || !evcat_split_tokens(bytes, len, &split)) {
        return lock_fail(walk, EVCAT_LOCK_SYNTAX, EVCAT_NO_INDEX, NULL);
    }
    if (evcat_token_is(&split.tokens[0], "range")) return range_line(walk, &split, bytes, len);
    if (evcat_token_is(&split.tokens[0], "head")) return head_line(walk, &split, bytes, len);
    return entry_line(walk, &split, bytes);
}

static evcat_lock_rc walk_text(lock_walk *walk, const uint8_t *text, size_t text_bytes) {
    size_t offset = 0;
    while (offset < text_bytes) {
        size_t len = 0;
        evcat_lock_rc verdict;
        walk->report->line++;
        if (!evcat_line_length(text + offset, text_bytes - offset, &len)) {
            return lock_fail(walk, EVCAT_LOCK_SYNTAX, EVCAT_NO_INDEX, NULL);
        }
        verdict = walk->report->line == FIRST_LINE ? first_line(walk, text + offset, len) : body_line(walk, text + offset, len);
        if (verdict != EVCAT_LOCK_OK) return verdict;
        offset += len + 1;
    }
    if (walk->head_seen) {
        walk->report->line = 0;
        return EVCAT_LOCK_OK;
    }
    walk->report->line++;
    return lock_fail(walk, EVCAT_LOCK_SYNTAX, EVCAT_NO_INDEX, NULL);
}

evcat_lock_rc evcat_lock_check(const ev_catalog *catalog, const uint8_t *text, size_t text_bytes,
                               evcat_lock_report *report) {
    lock_walk walk = {.catalog = catalog, .report = report, .next_entry = 0, .next_range = 0,
                      .current = EVCAT_NO_INDEX, .head_seen = false};
    if (report == NULL) return EVCAT_LOCK_ARG;
    report->result = EVCAT_LOCK_OK;
    report->line = 0;
    report->entry = EVCAT_NO_INDEX;
    report->expected[0] = '\0';
    if (catalog == NULL || text == NULL) return lock_fail(&walk, EVCAT_LOCK_ARG, EVCAT_NO_INDEX, NULL);
    if (evcat_check(catalog, NULL) != EVCAT_OK) return lock_fail(&walk, EVCAT_LOCK_SYNTAX, EVCAT_NO_INDEX, NULL);
    return walk_text(&walk, text, text_bytes);
}
