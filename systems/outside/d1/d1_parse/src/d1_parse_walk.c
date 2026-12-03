#include <string.h>

#include "lib/fmt/jnum/jnum.h"
#include "systems/outside/d1/d1_parse/src/d1_parse_rules.h"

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

static void skip_if_open(d1_parse_envelope *envelope, jpull_kind_t kind) {
    if (opens(kind)) envelope->skip_depth = 1;
}

static uint8_t top_member(core_str_t name) {
    if (named(name, "success")) return MEMBER_SUCCESS;
    if (named(name, "errors")) return MEMBER_ERRORS;
    if (named(name, "result")) return MEMBER_RESULT;
    return MEMBER_NONE;
}

static uint8_t inner_member(uint8_t place, core_str_t name) {
    if (place == D1_PARSE_AT_ERROR && named(name, "code")) return MEMBER_CODE;
    if (place == D1_PARSE_AT_ERROR && named(name, "message")) return MEMBER_MESSAGE;
    if (place == D1_PARSE_AT_RESULT && named(name, "results")) return MEMBER_RESULTS;
    if (place == D1_PARSE_AT_RESULT && named(name, "success")) return MEMBER_SUCCESS;
    if (place == D1_PARSE_AT_RESULT && named(name, "meta")) return MEMBER_META;
    if (place == D1_PARSE_AT_META && named(name, "changes")) return MEMBER_CHANGES;
    return MEMBER_NONE;
}

static void enter_if(d1_parse_envelope *envelope, const jpull_tok_t *tok, jpull_kind_t kind, uint8_t place) {
    if (tok->kind == kind) {
        envelope->place = place;
    } else {
        skip_if_open(envelope, tok->kind);
    }
}

static void on_top_value(d1_parse_envelope *envelope, const jpull_tok_t *tok) {
    if (envelope->member == MEMBER_SUCCESS) envelope->success = tok->kind == JP_TRUE;
    if (envelope->member == MEMBER_ERRORS) {
        enter_if(envelope, tok, JP_BEGIN_ARR, D1_PARSE_AT_ERRORS);
    } else if (envelope->member == MEMBER_RESULT) {
        enter_if(envelope, tok, JP_BEGIN_ARR, D1_PARSE_AT_RESULTS);
    } else {
        skip_if_open(envelope, tok->kind);
    }
}

static void on_error_value(d1_parse_walker *walker, const jpull_tok_t *tok) {
    d1_parse_envelope *envelope = &walker->envelope;
    if (envelope->member == MEMBER_CODE && tok->kind == JP_NUMBER && !tok->overlong) {
        envelope->code_ok = jnum_to_i64(tok->text, &envelope->error_code);
    }
    if (envelope->member == MEMBER_MESSAGE && tok->kind == JP_STRING && !tok->overlong) {
        envelope->error_row = (uint8_t)d1_parse_error_row(tok->text, walker->kind);
    }
    skip_if_open(envelope, tok->kind);
}

static void on_result_value(d1_parse_walker *walker, const jpull_tok_t *tok) {
    d1_parse_envelope *envelope = &walker->envelope;
    if (envelope->member == MEMBER_SUCCESS) envelope->result_failed = tok->kind == JP_FALSE;
    if (envelope->member == MEMBER_RESULTS && walker->family != D1_PARSE_NONE) {
        enter_if(envelope, tok, JP_BEGIN_ARR, D1_PARSE_AT_ROWS);
    } else if (envelope->member == MEMBER_META) {
        enter_if(envelope, tok, JP_BEGIN_OBJ, D1_PARSE_AT_META);
    } else {
        skip_if_open(envelope, tok->kind);
    }
}

static void on_meta_value(d1_parse_envelope *envelope, const jpull_tok_t *tok) {
    int64_t changes;
    if (envelope->member == MEMBER_CHANGES && tok->kind == JP_NUMBER && !tok->overlong &&
        jnum_to_i64(tok->text, &changes)) {
        envelope->changes = changes;
    }
    skip_if_open(envelope, tok->kind);
}

static uint8_t parent_of(uint8_t place) {
    if (place == D1_PARSE_AT_ERROR) return D1_PARSE_AT_ERRORS;
    if (place == D1_PARSE_AT_RESULT) return D1_PARSE_AT_RESULTS;
    if (place == D1_PARSE_AT_META) return D1_PARSE_AT_RESULT;
    return D1_PARSE_AT_AFTER;
}

static void on_object_value(d1_parse_walker *walker, const jpull_tok_t *tok) {
    d1_parse_envelope *envelope = &walker->envelope;
    if (envelope->place == D1_PARSE_AT_TOP) on_top_value(envelope, tok);
    else if (envelope->place == D1_PARSE_AT_ERROR) on_error_value(walker, tok);
    else if (envelope->place == D1_PARSE_AT_RESULT) on_result_value(walker, tok);
    else on_meta_value(envelope, tok);
    envelope->member = MEMBER_NONE;
}

static void on_object(d1_parse_walker *walker, const jpull_tok_t *tok) {
    d1_parse_envelope *envelope = &walker->envelope;
    if (tok->kind == JP_KEY) {
        envelope->member =
            envelope->place == D1_PARSE_AT_TOP ? top_member(tok->text) : inner_member(envelope->place, tok->text);
    } else if (tok->kind == JP_END_OBJ) {
        envelope->place = parent_of(envelope->place);
    } else {
        on_object_value(walker, tok);
    }
}

static void on_first_of(d1_parse_envelope *envelope, const jpull_tok_t *tok, uint8_t inside, bool *taken) {
    if (tok->kind == JP_END_ARR) {
        envelope->place = D1_PARSE_AT_TOP;
    } else if (tok->kind == JP_BEGIN_OBJ && !*taken) {
        *taken = true;
        envelope->place = inside;
        envelope->result_seen = envelope->result_seen || inside == D1_PARSE_AT_RESULT;
    } else {
        *taken = true;
        skip_if_open(envelope, tok->kind);
    }
}

static bool element_start(d1_parse_slice *slice, const jpull_tok_t *tok) {
    if (slice->element >= slice->slice_end) {
        slice->pause_offset = (uint32_t)tok->offset;
        slice->paused = true;
        return false;
    }
    if (slice->element == slice->first_row && !slice->live) {
        slice->live = tok->offset == slice->resume_offset;
        slice->misplaced = !slice->live;
        if (slice->misplaced) return false;
    }
    slice->element++;
    return true;
}

static void on_rows(d1_parse_walker *walker, const jpull_tok_t *tok) {
    if (tok->kind == JP_END_ARR) {
        walker->envelope.place = D1_PARSE_AT_RESULT;
    } else if (!element_start(&walker->slice, tok)) {
        return;
    } else if (tok->kind == JP_BEGIN_OBJ) {
        walker->envelope.place = D1_PARSE_AT_ROW;
        memset(&walker->row, 0, sizeof walker->row);
        walker->envelope.member = D1_PARSE_COL_NONE;
    } else {
        d1_parse_row_other(walker);
        skip_if_open(&walker->envelope, tok->kind);
    }
}

static void on_row(d1_parse_walker *walker, const jpull_tok_t *tok) {
    if (tok->kind == JP_KEY) {
        d1_parse_row_key(walker, tok->overlong ? (core_str_t){NULL, 0} : tok->text);
    } else if (tok->kind == JP_END_OBJ) {
        walker->envelope.place = D1_PARSE_AT_ROWS;
        d1_parse_row_end(walker);
    } else {
        d1_parse_row_value(walker, tok);
        skip_if_open(&walker->envelope, tok->kind);
    }
}

static bool skipping(d1_parse_envelope *envelope, jpull_kind_t kind) {
    if (envelope->skip_depth == 0) return false;
    if (opens(kind)) envelope->skip_depth++;
    if (closes(kind)) envelope->skip_depth--;
    return true;
}

static void on_token(d1_parse_walker *walker, const jpull_tok_t *tok) {
    d1_parse_envelope *envelope = &walker->envelope;
    if (envelope->shape_bad || skipping(envelope, tok->kind)) return;
    if (envelope->place == D1_PARSE_AT_ROOT) {
        envelope->place = D1_PARSE_AT_TOP;
        envelope->shape_bad = tok->kind != JP_BEGIN_OBJ;
    } else if (envelope->place == D1_PARSE_AT_ERRORS) {
        on_first_of(envelope, tok, D1_PARSE_AT_ERROR, &envelope->error_taken);
    } else if (envelope->place == D1_PARSE_AT_RESULTS) {
        on_first_of(envelope, tok, D1_PARSE_AT_RESULT, &envelope->result_taken);
    } else if (envelope->place == D1_PARSE_AT_ROWS) {
        on_rows(walker, tok);
    } else if (envelope->place == D1_PARSE_AT_ROW) {
        on_row(walker, tok);
    } else if (envelope->place != D1_PARSE_AT_AFTER) {
        on_object(walker, tok);
    }
}

static int halted(const d1_parse_walker *walker) {
    if (walker->slice.paused) return D1_PARSE_PAUSED;
    if (walker->slice.misplaced) return D1_PARSE_BROKEN;
    return walker->envelope.stopped ? D1_PARSE_STOPPED : D1_PARSE_COMPLETE;
}

int d1_parse_walk_run(d1_parse_walker *walker, core_str_t body) {
    jpull_limits_t limits = {.max_depth = D1_PARSE_DEPTH, .max_string = SIZE_MAX, .skip_overlong = true};
    jpull_tok_t tok;
    if (!jpull_init(&walker->parser, walker->token, sizeof walker->token, &limits) ||
        !jpull_feed(&walker->parser, body, true)) {
        return D1_PARSE_BROKEN;
    }
    for (size_t step = 0; step <= body.len + 1; step++) {
        jpull_kind_t kind = jpull_next(&walker->parser, &tok);
        if (kind == JP_END) return walker->slice.live ? D1_PARSE_COMPLETE : D1_PARSE_BROKEN;
        if (kind == JP_ERROR || kind == JP_NEED_MORE) return D1_PARSE_BROKEN;
        on_token(walker, &tok);
        if (halted(walker) != D1_PARSE_COMPLETE) return halted(walker);
    }
    return D1_PARSE_BROKEN;
}
