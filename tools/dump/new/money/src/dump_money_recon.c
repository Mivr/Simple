#include "systems/money/books/recon/recon.h"
#include "tools/dump/new/money/src/dump_money_parts.h"

static void print_match(dump_new_writer *writer, const recon_matches *book, uint32_t number) {
    const recon_match *match = recon_match_of(book, number);
    if (match == NULL) return;
    dump_new_begin(writer, "books.match");
    dump_new_unsigned(writer, "id", number);
    dump_new_signed(writer, "month", match->month_day);
    dump_new_unsigned(writer, "members", match->n_members);
    dump_new_unsigned(writer, "flags", match->flags);
    dump_new_signed(writer, "sum", match->sum_cents);
    dump_new_unsigned(writer, "opened_by", match->opened_by);
    dump_new_unsigned(writer, "dissolved_by", match->dissolved_by);
    dump_new_string(writer, "note", recon_text(book, number, BOOKS_RECON_TEXT_NOTE));
    dump_new_string(writer, "dissolve_note", recon_text(book, number, BOOKS_RECON_TEXT_DISSOLVE));
    dump_new_end(writer);
}

static void print_member(dump_new_writer *writer, const recon_member *member, size_t index) {
    dump_new_begin(writer, "books.member");
    dump_new_unsigned(writer, "match", member->match);
    dump_new_unsigned(writer, "index", index);
    dump_new_unsigned(writer, "kind", member->kind);
    dump_new_unsigned(writer, "reason", member->reason);
    dump_new_unsigned(writer, "undocumented", member->undocumented);
    dump_new_unsigned(writer, "ref", member->ref);
    dump_new_signed(writer, "night", member->night);
    dump_new_unsigned(writer, "payee", member->payee);
    dump_new_unsigned(writer, "decided_by", member->decided_by);
    dump_new_signed(writer, "amount", member->amount_cents);
    dump_new_unsigned(writer, "flags", member->flags);
    dump_new_end(writer);
}

static void print_members(dump_new_writer *writer, const recon_matches *book, uint32_t number) {
    const recon_member *members[RECON_MATCH_MEMBERS_MAX];
    size_t count = recon_members_of(book, number, members, RECON_MATCH_MEMBERS_MAX);
    for (size_t index = 0; index < count; index++) print_member(writer, members[index], index);
}

static void print_months(dump_new_writer *writer, const recon_matches *book) {
    size_t count = dump_money_clamp(book->n_months, RECON_MONTHS_CAP);
    for (size_t index = 0; index < count && dump_new_status(writer) == DUMP_NEW_OK; index++) {
        dump_new_begin(writer, "books.month");
        dump_new_signed(writer, "month", book->months[index].month_day);
        dump_new_unsigned(writer, "unbalanced", book->months[index].unbalanced);
        dump_new_end(writer);
    }
}

void dump_money_recon(dump_new_writer *writer) {
    const recon_matches *book = dump_new_state_of(writer, "books.matches", sizeof(recon_matches));
    size_t matches;
    if (book == NULL) return;
    matches = dump_money_clamp(book->n_matches, RECON_MATCHES_CAP);
    for (uint32_t number = 1; number <= matches && dump_new_status(writer) == DUMP_NEW_OK; number++) {
        print_match(writer, book, number);
        print_members(writer, book, number);
    }
    print_months(writer, book);
    dump_new_begin(writer, "books.recon_counts");
    dump_new_unsigned(writer, "matches", book->n_matches);
    dump_new_unsigned(writer, "members", book->n_members);
    dump_new_unsigned(writer, "rejected", book->n_rejected);
    dump_new_unsigned(writer, "refused", book->n_refused);
    dump_new_unsigned(writer, "months", book->n_months);
    dump_new_end(writer);
}
