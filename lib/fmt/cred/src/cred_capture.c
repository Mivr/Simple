#include <string.h>

#include "lib/fmt/cred/src/cred_scan.h"
#include "lib/fmt/jpull/jpull.h"

typedef struct cred_scan {
    jpull_t parser;
    core_str_t body;
    cred_ruleset *set;
    uint64_t depth;
    uint64_t nested_depth;
    uint32_t active;
} cred_scan;

typedef struct cred_key_hits {
    uint32_t direct;
    uint32_t parents;
    uint32_t escaped;
} cred_key_hits;

static bool number_symbol(char symbol) {
    return (symbol >= '0' && symbol <= '9') || symbol == '-' || symbol == '+' || symbol == '.' || symbol == 'e' ||
           symbol == 'E';
}

static uint64_t raw_end(core_str_t body, uint64_t offset, jpull_kind_t kind) {
    if (kind == JP_NUMBER) {
        while (offset < body.len && number_symbol(body.ptr[offset])) {
            offset++;
        }
        return offset;
    }
    while (offset < body.len && body.ptr[offset] != '"') {
        offset += body.ptr[offset] == '\\' ? CRED_SHORT_ESCAPE_BYTES : 1;
    }
    return offset < body.len ? offset : body.len;
}

static void record(cred_scan *scan, uint8_t rule, jpull_kind_t kind, uint64_t offset) {
    cred_sighting *sighting = &scan->set->sightings[rule];
    uint8_t which = sighting->seen;
    if (sighting->seen < CRED_SEEN_MAX) {
        sighting->seen++;
    }
    if (which >= CRED_SIGHTS || (kind != JP_STRING && kind != JP_NUMBER)) {
        return;
    }
    sighting->type[which] = kind == JP_STRING ? CRED_VALUE_STRING : CRED_VALUE_NUMBER;
    sighting->start[which] = (uint32_t)(kind == JP_STRING ? offset + 1 : offset);
    sighting->bytes[which] = (uint32_t)(raw_end(scan->body, sighting->start[which], kind) - sighting->start[which]);
}

static core_str_t part_for(const cred_scan *scan, const cred_rule *rule, uint32_t bit) {
    core_str_t none = {NULL, 0};
    if (scan->depth != 1) {
        return (scan->active & bit) != 0 ? cred_rule_child(rule) : none;
    }
    return rule->dot == 0 ? cred_rule_child(rule) : cred_rule_parent(rule);
}

static cred_key_hits match_key(const cred_scan *scan, uint64_t quote) {
    cred_key_hits hits = {0, 0, 0};
    for (uint8_t index = 0; index < scan->set->count; index++) {
        const cred_rule *rule = &scan->set->rules[index];
        uint32_t bit = 1U << index;
        core_str_t part = part_for(scan, rule, bit);
        cred_key_match match = part.len == 0 ? CRED_KEY_DIFFERENT : cred_key_compare(scan->body, quote + 1, part);
        if (match == CRED_KEY_DIFFERENT) {
            continue;
        }
        if (scan->depth == 1 && rule->dot > 0) {
            hits.parents |= bit;
        } else {
            hits.direct |= bit;
        }
        hits.escaped |= match == CRED_KEY_ESCAPED ? bit : 0;
    }
    return hits;
}

static void apply_hits(cred_scan *scan, const cred_key_hits *hits, jpull_kind_t kind, uint64_t offset) {
    for (uint8_t index = 0; index < scan->set->count; index++) {
        cred_sighting *sighting = &scan->set->sightings[index];
        uint32_t bit = 1U << index;
        if ((hits->direct & bit) != 0) {
            record(scan, index, kind, offset);
        }
        if ((hits->parents & bit) != 0 && sighting->parents < CRED_SEEN_MAX) {
            sighting->parents++;
        }
        sighting->escaped = sighting->escaped || (hits->escaped & bit) != 0;
    }
}

static void enter(cred_scan *scan, jpull_kind_t kind, uint32_t parents) {
    if (kind != JP_BEGIN_OBJ && kind != JP_BEGIN_ARR) {
        return;
    }
    scan->depth++;
    if (kind == JP_BEGIN_OBJ && parents != 0) {
        scan->active = parents;
        scan->nested_depth = scan->depth;
    }
}

static cred_rc take_key(cred_scan *scan, uint64_t quote) {
    jpull_tok_t token;
    jpull_kind_t kind;
    cred_key_hits hits = match_key(scan, quote);
    if ((hits.direct | hits.parents) == 0) {
        return CRED_OK;
    }
    kind = jpull_next(&scan->parser, &token);
    if (kind == JP_ERROR || kind == JP_NEED_MORE || kind == JP_END) {
        return CRED_MALFORMED;
    }
    apply_hits(scan, &hits, kind, token.offset);
    enter(scan, kind, hits.parents);
    return CRED_OK;
}

static cred_rc take_token(cred_scan *scan, jpull_kind_t kind, const jpull_tok_t *token) {
    bool keyed = scan->depth == 1 || (scan->active != 0 && scan->depth == scan->nested_depth);
    if (kind == JP_KEY && keyed) {
        return take_key(scan, token->offset);
    }
    if (kind == JP_END_OBJ || kind == JP_END_ARR) {
        scan->depth--;
        if (scan->depth < scan->nested_depth) {
            scan->active = 0;
            scan->nested_depth = 0;
        }
    }
    enter(scan, kind, 0);
    return CRED_OK;
}

static cred_rc walk_members(cred_scan *scan) {
    jpull_tok_t token;
    jpull_kind_t kind = jpull_next(&scan->parser, &token);
    if (kind != JP_BEGIN_OBJ) {
        return CRED_MALFORMED;
    }
    scan->depth = 1;
    for (kind = jpull_next(&scan->parser, &token); kind != JP_END; kind = jpull_next(&scan->parser, &token)) {
        cred_rc verdict;
        if (kind == JP_ERROR || kind == JP_NEED_MORE) {
            return CRED_MALFORMED;
        }
        verdict = take_token(scan, kind, &token);
        if (verdict != CRED_OK) {
            return verdict;
        }
    }
    return CRED_OK;
}

static bool scan_ready(cred_scan *scan, core_str_t body) {
    jpull_limits_t limits = jpull_limits_default();
    limits.skip_overlong = true;
    return jpull_init(&scan->parser, NULL, 0, &limits) && jpull_feed(&scan->parser, body, true);
}

cred_rc cred_scan_body(core_str_t body, cred_ruleset *set) {
    cred_scan scan;
    cred_rc verdict = CRED_MALFORMED;
    memset(&scan, 0, sizeof scan);
    scan.body = body;
    scan.set = set;
    if (body.ptr != NULL && body.len <= UINT32_MAX && scan_ready(&scan, body)) {
        verdict = walk_members(&scan);
    }
    cred_wipe(&scan.parser, sizeof scan.parser);
    return verdict;
}
