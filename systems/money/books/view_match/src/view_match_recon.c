#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_match/src/view_match_glue.h"

static const char *view_match_fixed_words(uint8_t reason) {
    switch (reason) {
    case BOOKS_RECON_REJECT_BAD_FIELD: return "the match is not valid (a field outside its limits)";
    case BOOKS_RECON_REJECT_FULL: return "the matches are full (16384 matches, 40960 items, or 255 matches on one item)";
    case BOOKS_RECON_REJECT_TEXTS_FULL: return "the text store of the matches is full";
    case BOOKS_RECON_REJECT_TEXT_ORDER: return "a text part came out of order";
    case BOOKS_RECON_REJECT_TEXT_DONE: return "the text is already complete with other content";
    case BOOKS_RECON_REJECT_NO_MONEY: return "a match starts with a bank line or a cash entry";
    default: return NULL;
    }
}

static bool view_match_put_fixed(rows *builder, uint8_t reason) {
    const char *words = view_match_fixed_words(reason);
    if (words == NULL) return false;
    rows_literal(builder, words);
    return true;
}

static void view_match_put_match_words(rows *builder, const view_match_failure *failure, const char *after) {
    rows_literal(builder, "match ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, failure->match);
    rows_literal(builder, after);
}

static void view_match_put_unknown(rows *builder, const view_match_failure *failure) {
    rows_literal(builder, "match ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, failure->match);
    if (failure->member_kind != 0u) {
        rows_literal(builder, " or ");
        view_match_put_member(builder, failure);
    }
    rows_literal(builder, " is not known");
}

static bool view_match_put_matched(rows *builder, const view_match_failure *failure) {
    switch (failure->reject) {
    case BOOKS_RECON_REJECT_UNKNOWN: view_match_put_unknown(builder, failure); return true;
    case BOOKS_RECON_REJECT_DISSOLVED: view_match_put_match_words(builder, failure, " is dissolved"); return true;
    case BOOKS_RECON_REJECT_MATCH_FULL: view_match_put_match_words(builder, failure, " already holds 32 items"); return true;
    case BOOKS_RECON_REJECT_CLOSED: view_match_put_closed(builder, failure->day); return true;
    case BOOKS_RECON_REJECT_SPAN: view_match_put_span(builder, failure); return true;
    default: return false;
    }
}

static void view_match_put_twice(rows *builder, const view_match_failure *failure) {
    view_match_put_member(builder, failure);
    rows_literal(builder, " is already in match ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, failure->match);
}

static bool view_match_put_of_item(rows *builder, const view_match_failure *failure) {
    if (failure->member_kind == 0u) return false;
    switch (failure->reject) {
    case BOOKS_RECON_REJECT_TWICE: view_match_put_twice(builder, failure); return true;
    case BOOKS_RECON_REJECT_OVER: view_match_put_over(builder, failure); return true;
    case BOOKS_RECON_REJECT_NOT_USABLE:
        view_match_put_member(builder, failure);
        view_match_put_not_usable(builder);
        return true;
    case BOOKS_RECON_REJECT_SIGN:
        view_match_put_member(builder, failure);
        rows_literal(builder, " has the wrong sign for this match");
        return true;
    default: return false;
    }
}

void view_match_put_recon_words(rows *builder, const view_match_failure *failure) {
    if (view_match_put_fixed(builder, failure->reject) || view_match_put_matched(builder, failure)) return;
    if (view_match_put_of_item(builder, failure)) return;
    rows_literal(builder, "the change is not valid (reason ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, failure->reject);
    rows_literal(builder, ")");
}
