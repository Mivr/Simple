#include <string.h>

#include "lib/fmt/jnum/jnum.h"
#include "systems/club/d1/d1wire/src/d1wire_internal.h"

enum {
    MEMBER_NONE,
    MEMBER_SUCCESS,
    MEMBER_ERRORS,
    MEMBER_RESULT,
    MEMBER_CODE,
    MEMBER_MESSAGE,
    MEMBER_RESULTS,
    MEMBER_META,
    MEMBER_CHANGES
};

static bool opens(jpull_kind_t kind) { return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR; }

static bool closes(jpull_kind_t kind) { return kind == JP_END_OBJ || kind == JP_END_ARR; }

static bool named(core_str_t name, const char *literal) { return core_str_eq(name, core_str_from_cstr(literal)); }

static void skip_if_open(d1_walk_t *walk, jpull_kind_t kind) {
    if (opens(kind)) walk->skip_depth = 1;
}

static uint8_t top_member(core_str_t name) {
    if (named(name, "success")) return MEMBER_SUCCESS;
    if (named(name, "errors")) return MEMBER_ERRORS;
    if (named(name, "result")) return MEMBER_RESULT;
    return MEMBER_NONE;
}

static uint8_t inner_member(d1_place_t place, core_str_t name) {
    if (place == D1_PLACE_ERROR && named(name, "code")) return MEMBER_CODE;
    if (place == D1_PLACE_ERROR && named(name, "message")) return MEMBER_MESSAGE;
    if (place == D1_PLACE_RESULT && named(name, "results")) return MEMBER_RESULTS;
    if (place == D1_PLACE_RESULT && named(name, "success")) return MEMBER_SUCCESS;
    if (place == D1_PLACE_RESULT && named(name, "meta")) return MEMBER_META;
    if (place == D1_PLACE_META && named(name, "changes")) return MEMBER_CHANGES;
    return MEMBER_NONE;
}

static void enter_if(d1_walk_t *walk, const jpull_tok_t *tok, jpull_kind_t kind, d1_place_t place) {
    if (tok->kind == kind) {
        walk->place = place;
    } else {
        skip_if_open(walk, tok->kind);
    }
}

static void on_top_value(d1_walk_t *walk, const jpull_tok_t *tok) {
    if (walk->member == MEMBER_SUCCESS) walk->success = tok->kind == JP_TRUE;
    if (walk->member == MEMBER_ERRORS) {
        enter_if(walk, tok, JP_BEGIN_ARR, D1_PLACE_ERRORS);
    } else if (walk->member == MEMBER_RESULT) {
        enter_if(walk, tok, JP_BEGIN_ARR, D1_PLACE_RESULTS);
    } else {
        skip_if_open(walk, tok->kind);
    }
}

static void on_error_value(d1_walk_t *walk, const jpull_tok_t *tok) {
    if (walk->member == MEMBER_CODE && tok->kind == JP_NUMBER && !tok->overlong) {
        walk->code_ok = jnum_to_i64(tok->text, &walk->error_code);
    }
    if (walk->member == MEMBER_MESSAGE && tok->kind == JP_STRING && !tok->overlong) {
        walk->error_row = (uint8_t)d1_error_row(tok->text, walk->kind);
    }
    skip_if_open(walk, tok->kind);
}

static void on_result_value(d1_walk_t *walk, const jpull_tok_t *tok) {
    if (walk->member == MEMBER_SUCCESS) walk->result_failed = tok->kind == JP_FALSE;
    if (walk->member == MEMBER_RESULTS && walk->family != D1_FAMILY_NONE) {
        enter_if(walk, tok, JP_BEGIN_ARR, D1_PLACE_ROWS);
    } else if (walk->member == MEMBER_META) {
        enter_if(walk, tok, JP_BEGIN_OBJ, D1_PLACE_META);
    } else {
        skip_if_open(walk, tok->kind);
    }
}

static void on_meta_value(d1_walk_t *walk, const jpull_tok_t *tok) {
    int64_t changes;
    if (walk->member == MEMBER_CHANGES && tok->kind == JP_NUMBER && !tok->overlong && jnum_to_i64(tok->text, &changes)) {
        walk->changes = changes;
    }
    skip_if_open(walk, tok->kind);
}

static d1_place_t parent_of(d1_place_t place) {
    switch (place) {
    case D1_PLACE_ERROR: return D1_PLACE_ERRORS;
    case D1_PLACE_RESULT: return D1_PLACE_RESULTS;
    case D1_PLACE_META: return D1_PLACE_RESULT;
    default: return D1_PLACE_AFTER;
    }
}

static void on_object_value(d1_walk_t *walk, const jpull_tok_t *tok) {
    switch (walk->place) {
    case D1_PLACE_TOP: on_top_value(walk, tok); break;
    case D1_PLACE_ERROR: on_error_value(walk, tok); break;
    case D1_PLACE_RESULT: on_result_value(walk, tok); break;
    default: on_meta_value(walk, tok); break;
    }
    walk->member = MEMBER_NONE;
}

static void on_object(d1_walk_t *walk, const jpull_tok_t *tok) {
    if (tok->kind == JP_KEY) {
        walk->member = walk->place == D1_PLACE_TOP ? top_member(tok->text) : inner_member(walk->place, tok->text);
    } else if (tok->kind == JP_END_OBJ) {
        walk->place = parent_of(walk->place);
    } else {
        on_object_value(walk, tok);
    }
}

static void on_first_of(d1_walk_t *walk, const jpull_tok_t *tok, d1_place_t inside, bool *taken) {
    if (tok->kind == JP_END_ARR) {
        walk->place = D1_PLACE_TOP;
    } else if (tok->kind == JP_BEGIN_OBJ && !*taken) {
        *taken = true;
        walk->place = inside;
        walk->result_seen = walk->result_seen || inside == D1_PLACE_RESULT;
    } else {
        *taken = true;
        skip_if_open(walk, tok->kind);
    }
}

static void on_rows(d1_walk_t *walk, const jpull_tok_t *tok) {
    if (tok->kind == JP_END_ARR) {
        walk->place = D1_PLACE_RESULT;
    } else if (tok->kind == JP_BEGIN_OBJ) {
        walk->place = D1_PLACE_ROW;
        d1_row_begin(walk);
    } else {
        d1_row_other(walk);
        skip_if_open(walk, tok->kind);
    }
}

static void on_row(d1_walk_t *walk, const jpull_tok_t *tok) {
    if (tok->kind == JP_KEY) {
        d1_row_key(walk, tok->overlong ? (core_str_t){NULL, 0} : tok->text);
    } else if (tok->kind == JP_END_OBJ) {
        walk->place = D1_PLACE_ROWS;
        d1_row_end(walk);
    } else {
        d1_row_value(walk, tok);
        skip_if_open(walk, tok->kind);
    }
}

static bool skipping(d1_walk_t *walk, jpull_kind_t kind) {
    if (walk->skip_depth == 0) return false;
    if (opens(kind)) walk->skip_depth++;
    if (closes(kind)) walk->skip_depth--;
    return true;
}

static void on_token(d1_walk_t *walk, const jpull_tok_t *tok) {
    if (walk->shape_bad || skipping(walk, tok->kind)) return;
    switch (walk->place) {
    case D1_PLACE_ROOT:
        walk->place = D1_PLACE_TOP;
        walk->shape_bad = tok->kind != JP_BEGIN_OBJ;
        return;
    case D1_PLACE_ERRORS: on_first_of(walk, tok, D1_PLACE_ERROR, &walk->error_taken); return;
    case D1_PLACE_RESULTS: on_first_of(walk, tok, D1_PLACE_RESULT, &walk->result_taken); return;
    case D1_PLACE_ROWS: on_rows(walk, tok); return;
    case D1_PLACE_ROW: on_row(walk, tok); return;
    case D1_PLACE_AFTER: return;
    default: on_object(walk, tok); return;
    }
}

d1_walk_rc_t d1_walk(d1_walk_t *walk, core_str_t body) {
    jpull_limits_t limits = {.max_depth = D1_PARSE_DEPTH, .max_string = SIZE_MAX, .skip_overlong = true};
    jpull_tok_t tok;
    if (!jpull_init(&walk->parser, walk->scratch, sizeof walk->scratch, &limits) || !jpull_feed(&walk->parser, body, true)) {
        return D1_WALK_BROKEN;
    }
    for (size_t step = 0; step <= body.len + 1; step++) {
        jpull_kind_t kind = jpull_next(&walk->parser, &tok);
        if (kind == JP_END) return D1_WALK_COMPLETE;
        if (kind == JP_ERROR || kind == JP_NEED_MORE) return D1_WALK_BROKEN;
        on_token(walk, &tok);
        if (walk->stopped) return D1_WALK_STOPPED;
    }
    return D1_WALK_BROKEN;
}
