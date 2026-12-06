#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/claims/claims.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/fmt/keyset/keyset.h"

enum {
    MODULUS_AT = KEYSET_STRING_SCRATCH,
    EXPONENT_AT = MODULUS_AT + RS256_MODULUS_MAX_BYTES,
    KID_AT = EXPONENT_AT + RS256_EXPONENT_MAX_BYTES,
    TRIAL_ALIGN = _Alignof(rs256_key_t),
    STAT_MAX = 255
};

_Static_assert(KID_AT + KEYSET_KID_BYTES <= KEYSET_SCRATCH_BYTES, "string scratch, n, e and kid fit the scratch");
_Static_assert(sizeof(rs256_key_t) + TRIAL_ALIGN <= KEYSET_STRING_SCRATCH, "a trial key fits the string scratch");

typedef enum member_t { MEMBER_KID, MEMBER_KTY, MEMBER_ALG, MEMBER_USE, MEMBER_N, MEMBER_E, MEMBER_OTHER } member_t;

typedef enum place_t { PLACE_ROOT, PLACE_TOP, PLACE_KEYS, PLACE_JWK, PLACE_AFTER } place_t;

typedef struct jwk_t {
    uint8_t seen;
    uint8_t good;
    uint8_t kid_len;
    size_t modulus_len;
    size_t exponent_len;
} jwk_t;

typedef struct walk_t {
    jpull_t parser;
    uint8_t *scratch;
    keyset_store_t *out;
    keyset_doc_stats_t *stats;
    size_t skip_depth;
    place_t place;
    member_t member;
    bool keys_next;
    bool keys_seen;
    bool shape_bad;
    bool duplicate;
    jwk_t jwk;
} walk_t;

static const char *const member_names[MEMBER_OTHER] = {"kid", "kty", "alg", "use", "n", "e"};

static uint8_t bit_of(member_t member) { return (uint8_t)(1u << member); }

static bool has(const jwk_t *jwk, member_t member) { return (jwk->good & bit_of(member)) != 0; }

static bool absent_or_good(const jwk_t *jwk, member_t member) {
    return (jwk->seen & bit_of(member)) == 0 || has(jwk, member);
}

static uint8_t saturating_inc(uint8_t count) { return count == STAT_MAX ? count : (uint8_t)(count + 1); }

static bool opens(jpull_kind_t kind) { return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR; }

static bool closes(jpull_kind_t kind) { return kind == JP_END_OBJ || kind == JP_END_ARR; }

static member_t member_of(core_str_t name) {
    for (int index = 0; index < MEMBER_OTHER; index++) {
        if (core_str_eq(name, core_str_from_cstr(member_names[index]))) {
            return (member_t)index;
        }
    }
    return MEMBER_OTHER;
}

static rs256_key_t *trial_key(uint8_t *scratch) {
    size_t skew = (TRIAL_ALIGN - (uintptr_t)scratch % TRIAL_ALIGN) % TRIAL_ALIGN;
    return (rs256_key_t *)(void *)(scratch + skew);
}

static bool decoded(core_str_t text, uint8_t *out, size_t cap, size_t *len) {
    return claims_decode(text, out, cap, len) == CLAIMS_OK;
}

static bool kid_good(walk_t *walk, core_str_t text) {
    if (!keyset_kid_ok(text)) {
        return false;
    }
    memcpy(walk->scratch + KID_AT, text.ptr, text.len);
    walk->jwk.kid_len = (uint8_t)text.len;
    return true;
}

static bool member_good(walk_t *walk, member_t member, core_str_t text) {
    switch (member) {
    case MEMBER_KID:
        return kid_good(walk, text);
    case MEMBER_KTY:
        return core_str_eq(text, core_str_from_cstr("RSA"));
    case MEMBER_ALG:
        return core_str_eq(text, core_str_from_cstr("RS256"));
    case MEMBER_USE:
        return core_str_eq(text, core_str_from_cstr("sig"));
    case MEMBER_N:
        return decoded(text, walk->scratch + MODULUS_AT, RS256_MODULUS_MAX_BYTES, &walk->jwk.modulus_len);
    case MEMBER_E:
        return decoded(text, walk->scratch + EXPONENT_AT, RS256_EXPONENT_MAX_BYTES, &walk->jwk.exponent_len);
    case MEMBER_OTHER:
        return false;
    }
    return false;
}

static bool jwk_usable(const jwk_t *jwk) {
    return has(jwk, MEMBER_KID) && has(jwk, MEMBER_KTY) && has(jwk, MEMBER_N) && has(jwk, MEMBER_E) &&
           absent_or_good(jwk, MEMBER_ALG) && absent_or_good(jwk, MEMBER_USE);
}

static bool kid_taken(const keyset_store_t *store, const keyset_key_t *key) {
    for (uint32_t index = 0; index < store->n_keys; index++) {
        const keyset_key_t *kept = &store->key[index];
        if (kept->kid_len == key->kid_len && memcmp(kept->kid, key->kid, key->kid_len) == 0) {
            return true;
        }
    }
    return false;
}

static void keep_key(walk_t *walk) {
    keyset_key_t *key = &walk->out->key[walk->out->n_keys];
    key->kid_len = walk->jwk.kid_len;
    memcpy(key->kid, walk->scratch + KID_AT, walk->jwk.kid_len);
    walk->duplicate = walk->duplicate || kid_taken(walk->out, key);
    walk->out->n_keys++;
    walk->stats->usable = saturating_inc(walk->stats->usable);
}

static bool key_set(walk_t *walk, rs256_key_t *target) {
    const uint8_t *modulus = walk->scratch + MODULUS_AT;
    const uint8_t *exponent = walk->scratch + EXPONENT_AT;
    return rs256_key_set(target, modulus, walk->jwk.modulus_len, exponent, walk->jwk.exponent_len) == RS256_OK;
}

static void jwk_finish(walk_t *walk) {
    bool room = walk->out->n_keys < KEYSET_KEYS_CAP;
    rs256_key_t *target = room ? &walk->out->key[walk->out->n_keys].key : trial_key(walk->scratch);
    if (!jwk_usable(&walk->jwk) || !key_set(walk, target)) {
        walk->stats->skipped = saturating_inc(walk->stats->skipped);
    } else if (!room) {
        walk->stats->dropped = saturating_inc(walk->stats->dropped);
    } else {
        keep_key(walk);
    }
}

static void on_root(walk_t *walk, const jpull_tok_t *token) {
    walk->place = PLACE_TOP;
    walk->shape_bad = token->kind != JP_BEGIN_OBJ;
}

static void on_top_value(walk_t *walk, const jpull_tok_t *token) {
    if (walk->keys_next) {
        walk->keys_next = false;
        walk->place = PLACE_KEYS;
        walk->shape_bad = token->kind != JP_BEGIN_ARR;
    } else if (opens(token->kind)) {
        walk->skip_depth = 1;
    }
}

static void on_top(walk_t *walk, const jpull_tok_t *token) {
    if (token->kind == JP_KEY) {
        walk->keys_next = core_str_eq(token->text, core_str_from_cstr("keys"));
        walk->shape_bad = walk->keys_next && walk->keys_seen;
        walk->keys_seen = walk->keys_seen || walk->keys_next;
    } else if (token->kind == JP_END_OBJ) {
        walk->place = PLACE_AFTER;
    } else {
        on_top_value(walk, token);
    }
}

static void on_keys(walk_t *walk, const jpull_tok_t *token) {
    if (token->kind == JP_END_ARR) {
        walk->place = PLACE_TOP;
    } else if (token->kind == JP_BEGIN_OBJ) {
        walk->place = PLACE_JWK;
        walk->member = MEMBER_OTHER;
        memset(&walk->jwk, 0, sizeof walk->jwk);
    } else {
        walk->shape_bad = true;
    }
}

static void on_jwk_key(walk_t *walk, core_str_t name) {
    walk->member = member_of(name);
    if (walk->member == MEMBER_OTHER) {
        return;
    }
    walk->shape_bad = (walk->jwk.seen & bit_of(walk->member)) != 0;
    walk->jwk.seen |= bit_of(walk->member);
}

static bool named_string(const walk_t *walk, const jpull_tok_t *token) {
    return token->kind == JP_STRING && !token->overlong && walk->member != MEMBER_OTHER;
}

static void on_jwk_value(walk_t *walk, const jpull_tok_t *token) {
    if (named_string(walk, token) && member_good(walk, walk->member, token->text)) {
        walk->jwk.good |= bit_of(walk->member);
    }
    if (opens(token->kind)) {
        walk->skip_depth = 1;
    }
    walk->member = MEMBER_OTHER;
}

static void on_jwk(walk_t *walk, const jpull_tok_t *token) {
    if (token->kind == JP_KEY) {
        on_jwk_key(walk, token->text);
    } else if (token->kind == JP_END_OBJ) {
        walk->place = PLACE_KEYS;
        jwk_finish(walk);
    } else {
        on_jwk_value(walk, token);
    }
}

static bool skipping(walk_t *walk, jpull_kind_t kind) {
    if (walk->skip_depth == 0) {
        return false;
    }
    if (opens(kind)) {
        walk->skip_depth++;
    } else if (closes(kind)) {
        walk->skip_depth--;
    }
    return true;
}

static void on_place(walk_t *walk, const jpull_tok_t *token) {
    switch (walk->place) {
    case PLACE_ROOT:
        on_root(walk, token);
        return;
    case PLACE_TOP:
        on_top(walk, token);
        return;
    case PLACE_KEYS:
        on_keys(walk, token);
        return;
    case PLACE_JWK:
        on_jwk(walk, token);
        return;
    case PLACE_AFTER:
        return;
    }
}

static void on_token(walk_t *walk, const jpull_tok_t *token) {
    if (walk->shape_bad || skipping(walk, token->kind)) {
        return;
    }
    on_place(walk, token);
}

static bool walk_start(walk_t *walk, core_str_t body) {
    jpull_limits_t limits = {.max_depth = KEYSET_DEPTH_MAX, .max_string = SIZE_MAX, .skip_overlong = true};
    return jpull_init(&walk->parser, walk->scratch, KEYSET_STRING_SCRATCH, &limits) &&
           jpull_feed(&walk->parser, body, true);
}

static bool walk_run(walk_t *walk, size_t body_len) {
    jpull_tok_t token;
    for (size_t step = 0; step <= body_len + 1; step++) {
        jpull_kind_t kind = jpull_next(&walk->parser, &token);
        if (kind == JP_END) {
            return true;
        }
        if (kind == JP_ERROR || kind == JP_NEED_MORE) {
            return false;
        }
        on_token(walk, &token);
    }
    return false;
}

static keyset_doc_rc_t walk_verdict(const walk_t *walk) {
    if (walk->shape_bad || !walk->keys_seen) {
        return KEYSET_E_SHAPE;
    }
    if (walk->duplicate) {
        return KEYSET_E_DUPLICATE_KID;
    }
    return walk->out->n_keys == 0 ? KEYSET_E_NO_KEYS : KEYSET_OK;
}

static bool doc_args_ok(core_str_t body, keyset_scratch_t scratch, const keyset_store_t *out,
                        const keyset_doc_stats_t *stats) {
    return out != NULL && stats != NULL && scratch.bytes != NULL && scratch.cap >= KEYSET_SCRATCH_BYTES &&
           (body.ptr != NULL || body.len == 0);
}

keyset_doc_rc_t keyset_parse_doc(core_str_t body, keyset_scratch_t scratch, keyset_store_t *out,
                                 keyset_doc_stats_t *stats) {
    walk_t walk;
    if (!doc_args_ok(body, scratch, out, stats)) {
        return KEYSET_E_ARG;
    }
    if (body.len > KEYSET_DOC_MAX) {
        return KEYSET_E_TOO_LARGE;
    }
    memset(&walk, 0, sizeof walk);
    memset(out, 0, sizeof *out);
    memset(stats, 0, sizeof *stats);
    walk.scratch = scratch.bytes;
    walk.out = out;
    walk.stats = stats;
    if (!walk_start(&walk, body) || !walk_run(&walk, body.len)) {
        return KEYSET_E_JSON;
    }
    return walk_verdict(&walk);
}
