#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/claims/claims.h"
#include "lib/fmt/jpull/jpull.h"
#include "systems/club/access/keywire/keywire.h"

enum {
    MODULUS_AT = KEYWIRE_STRING_SCRATCH,
    EXPONENT_AT = MODULUS_AT + RS256_MODULUS_MAX_BYTES,
    KID_AT = EXPONENT_AT + RS256_EXPONENT_MAX_BYTES,
    TRIAL_ALIGN = _Alignof(rs256_key_t),
    STAT_MAX = 255
};

_Static_assert(KID_AT + KEYWIRE_KID_BYTES <= KEYWIRE_SCRATCH_BYTES, "string scratch, n, e and kid fit the scratch");
_Static_assert(sizeof(rs256_key_t) + TRIAL_ALIGN <= KEYWIRE_STRING_SCRATCH, "a trial key fits the string scratch");

typedef enum { MEMBER_KID, MEMBER_KTY, MEMBER_ALG, MEMBER_USE, MEMBER_N, MEMBER_E, MEMBER_OTHER } member_t;

typedef enum { PLACE_ROOT, PLACE_TOP, PLACE_KEYS, PLACE_JWK, PLACE_AFTER } place_t;

typedef struct {
    uint8_t seen;
    uint8_t good;
    uint8_t kid_len;
    size_t n_len;
    size_t e_len;
} jwk_t;

typedef struct {
    jpull_t parser;
    uint8_t *scratch;
    keywire_store_t *out;
    keywire_doc_stats_t *stats;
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
    for (int at = 0; at < MEMBER_OTHER; at++) {
        if (core_str_eq(name, core_str_from_cstr(member_names[at]))) {
            return (member_t)at;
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

static bool kid_good(walk_t *w, core_str_t text) {
    if (!keywire_kid_ok(text)) {
        return false;
    }
    memcpy(w->scratch + KID_AT, text.ptr, text.len);
    w->jwk.kid_len = (uint8_t)text.len;
    return true;
}

static bool member_good(walk_t *w, member_t member, core_str_t text) {
    switch (member) {
    case MEMBER_KID:
        return kid_good(w, text);
    case MEMBER_KTY:
        return core_str_eq(text, core_str_from_cstr("RSA"));
    case MEMBER_ALG:
        return core_str_eq(text, core_str_from_cstr("RS256"));
    case MEMBER_USE:
        return core_str_eq(text, core_str_from_cstr("sig"));
    case MEMBER_N:
        return decoded(text, w->scratch + MODULUS_AT, RS256_MODULUS_MAX_BYTES, &w->jwk.n_len);
    case MEMBER_E:
        return decoded(text, w->scratch + EXPONENT_AT, RS256_EXPONENT_MAX_BYTES, &w->jwk.e_len);
    case MEMBER_OTHER:
        return false;
    }
    return false;
}

static bool jwk_usable(const jwk_t *jwk) {
    return has(jwk, MEMBER_KID) && has(jwk, MEMBER_KTY) && has(jwk, MEMBER_N) && has(jwk, MEMBER_E) &&
           absent_or_good(jwk, MEMBER_ALG) && absent_or_good(jwk, MEMBER_USE);
}

static bool kid_taken(const keywire_store_t *store, const keywire_key_t *key) {
    for (uint32_t at = 0; at < store->n_keys; at++) {
        if (store->key[at].kid_len == key->kid_len && memcmp(store->key[at].kid, key->kid, key->kid_len) == 0) {
            return true;
        }
    }
    return false;
}

static void keep_key(walk_t *w) {
    keywire_key_t *key = &w->out->key[w->out->n_keys];
    key->kid_len = w->jwk.kid_len;
    memcpy(key->kid, w->scratch + KID_AT, w->jwk.kid_len);
    w->duplicate = w->duplicate || kid_taken(w->out, key);
    w->out->n_keys++;
    w->stats->usable = saturating_inc(w->stats->usable);
}

static void jwk_finish(walk_t *w) {
    bool room = w->out->n_keys < KEYWIRE_KEYS_CAP;
    rs256_key_t *target = room ? &w->out->key[w->out->n_keys].key : trial_key(w->scratch);
    const uint8_t *n = w->scratch + MODULUS_AT;
    const uint8_t *e = w->scratch + EXPONENT_AT;
    if (!jwk_usable(&w->jwk) || rs256_key_set(target, n, w->jwk.n_len, e, w->jwk.e_len) != RS256_OK) {
        w->stats->skipped = saturating_inc(w->stats->skipped);
    } else if (!room) {
        w->stats->dropped = saturating_inc(w->stats->dropped);
    } else {
        keep_key(w);
    }
}

static void on_root(walk_t *w, const jpull_tok_t *tok) {
    w->place = PLACE_TOP;
    w->shape_bad = tok->kind != JP_BEGIN_OBJ;
}

static void on_top_value(walk_t *w, const jpull_tok_t *tok) {
    if (w->keys_next) {
        w->keys_next = false;
        w->place = PLACE_KEYS;
        w->shape_bad = tok->kind != JP_BEGIN_ARR;
    } else if (opens(tok->kind)) {
        w->skip_depth = 1;
    }
}

static void on_top(walk_t *w, const jpull_tok_t *tok) {
    if (tok->kind == JP_KEY) {
        w->keys_next = core_str_eq(tok->text, core_str_from_cstr("keys"));
        w->shape_bad = w->keys_next && w->keys_seen;
        w->keys_seen = w->keys_seen || w->keys_next;
    } else if (tok->kind == JP_END_OBJ) {
        w->place = PLACE_AFTER;
    } else {
        on_top_value(w, tok);
    }
}

static void on_keys(walk_t *w, const jpull_tok_t *tok) {
    if (tok->kind == JP_END_ARR) {
        w->place = PLACE_TOP;
    } else if (tok->kind == JP_BEGIN_OBJ) {
        w->place = PLACE_JWK;
        w->member = MEMBER_OTHER;
        memset(&w->jwk, 0, sizeof w->jwk);
    } else {
        w->shape_bad = true;
    }
}

static void on_jwk_key(walk_t *w, core_str_t name) {
    w->member = member_of(name);
    if (w->member == MEMBER_OTHER) {
        return;
    }
    w->shape_bad = (w->jwk.seen & bit_of(w->member)) != 0;
    w->jwk.seen |= bit_of(w->member);
}

static void on_jwk_value(walk_t *w, const jpull_tok_t *tok) {
    if (tok->kind == JP_STRING && !tok->overlong && w->member != MEMBER_OTHER && member_good(w, w->member, tok->text)) {
        w->jwk.good |= bit_of(w->member);
    }
    if (opens(tok->kind)) {
        w->skip_depth = 1;
    }
    w->member = MEMBER_OTHER;
}

static void on_jwk(walk_t *w, const jpull_tok_t *tok) {
    if (tok->kind == JP_KEY) {
        on_jwk_key(w, tok->text);
    } else if (tok->kind == JP_END_OBJ) {
        w->place = PLACE_KEYS;
        jwk_finish(w);
    } else {
        on_jwk_value(w, tok);
    }
}

static bool skipping(walk_t *w, jpull_kind_t kind) {
    if (w->skip_depth == 0) {
        return false;
    }
    if (opens(kind)) {
        w->skip_depth++;
    } else if (closes(kind)) {
        w->skip_depth--;
    }
    return true;
}

static void on_token(walk_t *w, const jpull_tok_t *tok) {
    if (w->shape_bad || skipping(w, tok->kind)) {
        return;
    }
    switch (w->place) {
    case PLACE_ROOT:
        on_root(w, tok);
        return;
    case PLACE_TOP:
        on_top(w, tok);
        return;
    case PLACE_KEYS:
        on_keys(w, tok);
        return;
    case PLACE_JWK:
        on_jwk(w, tok);
        return;
    case PLACE_AFTER:
        return;
    }
}

static bool walk_start(walk_t *w, core_str_t body, uint8_t *scratch) {
    jpull_limits_t limits = {.max_depth = KEYWIRE_DEPTH_MAX, .max_string = SIZE_MAX, .skip_overlong = true};
    return jpull_init(&w->parser, scratch, KEYWIRE_STRING_SCRATCH, &limits) && jpull_feed(&w->parser, body, true);
}

static bool walk_run(walk_t *w, size_t body_len) {
    jpull_tok_t tok;
    for (size_t step = 0; step <= body_len + 1; step++) {
        jpull_kind_t kind = jpull_next(&w->parser, &tok);
        if (kind == JP_END) {
            return true;
        }
        if (kind == JP_ERROR || kind == JP_NEED_MORE) {
            return false;
        }
        on_token(w, &tok);
    }
    return false;
}

static keywire_doc_rc_t walk_verdict(const walk_t *w) {
    if (w->shape_bad || !w->keys_seen) {
        return KEYWIRE_E_SHAPE;
    }
    if (w->duplicate) {
        return KEYWIRE_E_DUPLICATE_KID;
    }
    return w->out->n_keys == 0 ? KEYWIRE_E_NO_KEYS : KEYWIRE_OK;
}

static bool doc_args_ok(core_str_t body, const void *scratch, size_t scratch_cap, const keywire_store_t *out,
                        const keywire_doc_stats_t *stats) {
    return out != NULL && stats != NULL && scratch != NULL && scratch_cap >= KEYWIRE_SCRATCH_BYTES &&
           (body.ptr != NULL || body.len == 0);
}

keywire_doc_rc_t keywire_parse_doc(core_str_t body, void *scratch, size_t scratch_cap, keywire_store_t *out,
                                   keywire_doc_stats_t *stats) {
    walk_t w;
    if (!doc_args_ok(body, scratch, scratch_cap, out, stats)) {
        return KEYWIRE_E_ARG;
    }
    if (body.len > KEYWIRE_DOC_MAX) {
        return KEYWIRE_E_TOO_LARGE;
    }
    memset(&w, 0, sizeof w);
    memset(out, 0, sizeof *out);
    memset(stats, 0, sizeof *stats);
    w.scratch = scratch;
    w.out = out;
    w.stats = stats;
    if (!walk_start(&w, body, scratch) || !walk_run(&w, body.len)) {
        return KEYWIRE_E_JSON;
    }
    return walk_verdict(&w);
}
