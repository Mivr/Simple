#include "tools/dump/old/src/dump_old_books.h"
#include "tools/dump/old/src/dump_old_walk.h"

static void print_match(dump_old_writer *writer, const recon_slice_t *slice, uint32_t number) {
    const recon_match_t *match = recon_match(slice, number);
    dump_old_begin(writer, "books.match");
    dump_old_unsigned(writer, "id", number);
    dump_old_signed(writer, "month", match->month_day);
    dump_old_unsigned(writer, "members", match->n_members);
    dump_old_unsigned(writer, "flags", match->flags);
    dump_old_signed(writer, "sum", match->sum_cents);
    dump_old_unsigned(writer, "opened_by", match->opened_by);
    dump_old_unsigned(writer, "dissolved_by", match->dissolved_by);
    dump_old_string(writer, "note", recon_text(slice, number, RECON_TEXT_NOTE));
    dump_old_string(writer, "dissolve_note", recon_text(slice, number, RECON_TEXT_DISSOLVE));
    dump_old_end(writer);
}

static void print_member(dump_old_writer *writer, const recon_member_rec_t *member, size_t index) {
    dump_old_begin(writer, "books.member");
    dump_old_unsigned(writer, "match", member->match);
    dump_old_unsigned(writer, "index", index);
    dump_old_unsigned(writer, "kind", member->kind);
    dump_old_unsigned(writer, "reason", member->reason);
    dump_old_unsigned(writer, "undocumented", member->undocumented);
    dump_old_unsigned(writer, "ref", member->ref);
    dump_old_signed(writer, "night", member->night);
    dump_old_unsigned(writer, "payee", member->payee);
    dump_old_unsigned(writer, "decided_by", member->decided_by);
    dump_old_signed(writer, "amount", member->amount_cents);
    dump_old_unsigned(writer, "flags", member->flags);
    dump_old_end(writer);
}

static void print_members(dump_old_writer *writer, const recon_slice_t *slice, uint32_t number) {
    const recon_member_rec_t *members[RECON_MATCH_MEMBERS_MAX];
    size_t count = recon_members(slice, number, members, RECON_MATCH_MEMBERS_MAX);
    for (size_t index = 0; index < count; index++) print_member(writer, members[index], index);
}

static void print_months(dump_old_writer *writer, const recon_slice_t *slice) {
    size_t count = dump_old_clamp(slice->n_months, RECON_MONTHS_CAP);
    for (size_t index = 0; index < count && dump_old_status(writer) == DUMP_OLD_OK; index++) {
        dump_old_begin(writer, "books.month");
        dump_old_signed(writer, "month", slice->months[index].month_day);
        dump_old_unsigned(writer, "unbalanced", slice->months[index].unbalanced);
        dump_old_end(writer);
    }
}

void dump_old_books_recon(dump_old_writer *writer, const recon_slice_t *slice) {
    size_t matches = dump_old_clamp(slice->n_matches, RECON_MATCHES_CAP);
    for (uint32_t number = 1; number <= matches && dump_old_status(writer) == DUMP_OLD_OK; number++) {
        print_match(writer, slice, number);
        print_members(writer, slice, number);
    }
    print_months(writer, slice);
    dump_old_begin(writer, "books.recon_counts");
    dump_old_unsigned(writer, "matches", slice->n_matches);
    dump_old_unsigned(writer, "members", slice->n_members);
    dump_old_unsigned(writer, "rejected", slice->n_rejected);
    dump_old_unsigned(writer, "refused", slice->n_refused);
    dump_old_unsigned(writer, "months", slice->n_months);
    dump_old_end(writer);
}
