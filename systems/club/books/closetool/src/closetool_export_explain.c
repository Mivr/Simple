#include "systems/club/books/closetool/src/closetool_export.h"

enum { TRANSFER_DAYS = 7, PAIR_MATCHES = 4 };

static const char *const reason_words[] = {"", "fee", "card income", "salary", "contributions", "owner",
                                           "own transfer", "refund", "no document", "other", "vat", "other tax",
                                           "count difference"};

static bool own_transfer_match(const closetool_run_t *run, uint32_t match) {
    const recon_match_t *record = recon_match(run->recon, match);
    uint32_t index;
    if (record == NULL || (record->flags & RECON_MATCH_DISSOLVED) != 0) return false;
    for (index = record->first; index != 0 && index <= run->recon->n_members;) {
        const recon_member_rec_t *member = &run->recon->members[index - 1u];
        if (member->kind == RECON_REASON && member->reason == RECON_REASON_OWN_TRANSFER) return true;
        index = member->next > index ? member->next : 0;
    }
    return false;
}

static bool paired_line(const closetool_run_t *run, uint32_t line, uint32_t other) {
    const bankbook_line_t *mine = bankbook_line(run->book, line);
    const bankbook_line_t *theirs = bankbook_line(run->book, other);
    int64_t mine_euro = 0, theirs_euro = 0;
    uint32_t found[PAIR_MATCHES];
    size_t count, position;
    if (theirs == NULL || theirs->account == mine->account || theirs->void_reason != 0) return false;
    if (theirs->booked_day < mine->booked_day - TRANSFER_DAYS || theirs->booked_day > mine->booked_day + TRANSFER_DAYS) {
        return false;
    }
    if (!bankbook_line_euro(run->book, line, &mine_euro) || !bankbook_line_euro(run->book, other, &theirs_euro)) {
        return false;
    }
    if (mine_euro != -theirs_euro) return false;
    count = recon_matches_of(run->recon, RECON_LINE, other, found, PAIR_MATCHES);
    for (position = 0; position < count; position++) {
        if (own_transfer_match(run, found[position])) return true;
    }
    return false;
}

static void put_own_transfer(core_buf_t *text, const closetool_run_t *run, uint8_t kind, uint32_t ref) {
    uint32_t other;
    if (kind == RECON_LINE && run->book != NULL) {
        for (other = 1; bankbook_line(run->book, other) != NULL; other++) {
            if (other == ref || !paired_line(run, ref, other)) continue;
            closetool_put(text, "own transfer ");
            closetool_put_account_label(text, run, bankbook_line(run->book, other)->account);
            return;
        }
    }
    closetool_put(text, "in transit");
}

static void put_reason(core_buf_t *text, const closetool_run_t *run, const recon_member_rec_t *member, uint8_t kind,
                       uint32_t ref) {
    uint8_t reason = member->reason;
    if (reason == RECON_REASON_OWN_TRANSFER) {
        put_own_transfer(text, run, kind, ref);
        return;
    }
    closetool_put(text, reason < sizeof reason_words / sizeof reason_words[0] ? reason_words[reason] : "other");
    if (reason == RECON_REASON_CARD_INCOME && member->night != 0) {
        core_buf_put_char(text, ' ');
        closetool_put_date(text, member->night);
    }
    if (reason == RECON_REASON_OTHER) {
        closetool_put(text, ": ");
        closetool_put_str(text, recon_text(run->recon, member->match, RECON_TEXT_NOTE));
    }
}

static void put_member(core_buf_t *text, const closetool_run_t *run, const recon_member_rec_t *member, uint8_t kind,
                       uint32_t ref) {
    if (member->kind == RECON_INVOICE) {
        closetool_put(text, "invoice ");
        closetool_put_str(text, closetool_file_text(run, member->ref, INVOICES_FIELD_NUMBER));
        core_buf_put_char(text, ' ');
        closetool_put_str(text, closetool_file_text(run, member->ref, INVOICES_FIELD_SUPPLIER));
    } else if (member->kind == RECON_REQUEST) {
        closetool_put(text, "request ");
        core_buf_put_u64(text, member->ref);
    } else {
        put_reason(text, run, member, kind, ref);
    }
}

static bool explanation(const recon_member_rec_t *member) {
    return member->kind == RECON_INVOICE || member->kind == RECON_REQUEST || member->kind == RECON_REASON;
}

static bool put_match(core_buf_t *text, const closetool_run_t *run, uint32_t match, uint8_t kind, uint32_t ref,
                      bool joined) {
    const recon_match_t *record = recon_match(run->recon, match);
    uint32_t index;
    for (index = record->first; index != 0 && index <= run->recon->n_members;) {
        const recon_member_rec_t *member = &run->recon->members[index - 1u];
        index = member->next > index ? member->next : 0;
        if (!explanation(member)) continue;
        if (joined) closetool_put(text, " + ");
        joined = true;
        put_member(text, run, member, kind, ref);
    }
    return joined;
}

void closetool_put_explained(core_buf_t *text, const closetool_run_t *run, uint8_t kind, uint32_t ref) {
    uint32_t matches[RECON_MATCH_MEMBERS_MAX];
    size_t count, position;
    bool joined = false;
    if (run->recon == NULL) return;
    count = recon_matches_of(run->recon, kind, ref, matches, RECON_MATCH_MEMBERS_MAX);
    for (position = 0; position < count; position++) {
        const recon_match_t *record = recon_match(run->recon, matches[position]);
        if (record == NULL || (record->flags & RECON_MATCH_DISSOLVED) != 0) continue;
        joined = put_match(text, run, matches[position], kind, ref, joined);
    }
}
