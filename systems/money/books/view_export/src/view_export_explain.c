#include "systems/money/books/view_export/src/view_export_glue.h"

enum { VIEW_EXPORT_DATE_BYTES = 16 };

static const char *const view_export_reasons[] = {"", "fee", "card income", "salary", "contributions", "owner",
                                                  "own transfer", "refund", "no document", "other", "vat", "other tax",
                                                  "count difference"};

static bool view_export_own_transfer_match(const view_export_inputs *reads, uint32_t match) {
    const recon_matches *book = reads->matches;
    const recon_member **members = reads->scratch->inner;
    const recon_match *record = recon_match_of(book, match);
    size_t count;
    if (record == NULL || (record->flags & RECON_MATCH_DISSOLVED) != 0u) return false;
    count = recon_members_of(book, match, members, RECON_MATCH_MEMBERS_MAX);
    for (size_t place = 0; place < count; place++) {
        if (members[place]->kind == BOOKS_MEMBER_REASON && members[place]->reason == BOOKS_REASON_OWN_TRANSFER) return true;
    }
    return false;
}

static bool view_export_amounts_pair(const bankbook_book *book, uint32_t line, uint32_t other) {
    const books_bankbook_line_set *mine = bankbook_line_of(book, line);
    const books_bankbook_line_set *theirs = bankbook_line_of(book, other);
    int64_t mine_euro = 0;
    int64_t theirs_euro = 0;
    if (mine == NULL || theirs == NULL || theirs->account == mine->account || theirs->void_reason != 0u) return false;
    if (theirs->booked_day < mine->booked_day - VIEW_EXPORT_TRANSFER_DAYS) return false;
    if (theirs->booked_day > mine->booked_day + VIEW_EXPORT_TRANSFER_DAYS) return false;
    if (!bankbook_line_euro(book, line, &mine_euro) || !bankbook_line_euro(book, other, &theirs_euro)) return false;
    return mine_euro == -theirs_euro;
}

static bool view_export_paired_line(const view_export_inputs *reads, uint32_t line, uint32_t other) {
    uint32_t found[VIEW_EXPORT_PAIR_MATCHES];
    size_t count;
    if (!view_export_amounts_pair(reads->book, line, other)) return false;
    count = recon_matches_of(reads->matches, (recon_ref){.ref = other, .kind = BOOKS_MEMBER_LINE}, found,
                             VIEW_EXPORT_PAIR_MATCHES);
    for (size_t place = 0; place < count; place++) {
        if (view_export_own_transfer_match(reads, found[place])) return true;
    }
    return false;
}

static void view_export_put_account_text(core_buf_t *text, const bankbook_book *book, uint32_t account) {
    core_str_t label;
    bankbook_account_label(book, account, &label);
    if (label.ptr == NULL || label.len == 0u) {
        core_buf_put_str(text, core_str_from_cstr("account "));
        core_buf_put_u64(text, account);
        return;
    }
    core_buf_put_str(text, label);
}

typedef struct view_export_explaining {
    core_buf_t *text;
    const view_export_inputs *reads;
    recon_ref subject;
    bool joined;
    uint8_t reserved[7];
} view_export_explaining;

static void view_export_put_own_transfer(const view_export_explaining *explaining) {
    const view_export_inputs *reads = explaining->reads;
    const books_bankbook_line_set *other_line;
    if (explaining->subject.kind == BOOKS_MEMBER_LINE) {
        for (uint32_t other = 1; (other_line = bankbook_line_of(reads->book, other)) != NULL; other++) {
            if (other == explaining->subject.ref || !view_export_paired_line(reads, explaining->subject.ref, other)) continue;
            core_buf_put_str(explaining->text, core_str_from_cstr("own transfer "));
            view_export_put_account_text(explaining->text, reads->book, other_line->account);
            return;
        }
    }
    core_buf_put_str(explaining->text, core_str_from_cstr("in transit"));
}

static void view_export_put_reason(const view_export_explaining *explaining, const recon_member *member) {
    char day[VIEW_EXPORT_DATE_BYTES];
    core_buf_t *text = explaining->text;
    uint8_t reason = member->reason;
    if (reason == BOOKS_REASON_OWN_TRANSFER) {
        view_export_put_own_transfer(explaining);
        return;
    }
    core_buf_put_str(text, core_str_from_cstr(reason < sizeof view_export_reasons / sizeof view_export_reasons[0]
                                                  ? view_export_reasons[reason] : "other"));
    if (reason == BOOKS_REASON_CARD_INCOME && member->night != 0) {
        core_buf_put_char(text, ' ');
        core_buf_put(text, day, words_date_text(member->night, day, sizeof day));
    }
    if (reason == BOOKS_REASON_OTHER) {
        core_buf_put_str(text, core_str_from_cstr(": "));
        core_buf_put_str(text, recon_text(explaining->reads->matches, member->match, BOOKS_RECON_TEXT_NOTE));
    }
}

static void view_export_put_member(const view_export_explaining *explaining, const recon_member *member) {
    const money_invoices_slice *invoices = explaining->reads->invoices;
    core_buf_t *text = explaining->text;
    if (member->kind == BOOKS_MEMBER_INVOICE) {
        core_buf_put_str(text, core_str_from_cstr("invoice "));
        core_buf_put_str(text, money_invoices_text_of(invoices, member->ref, INVOICES_FIELD_NUMBER));
        core_buf_put_char(text, ' ');
        core_buf_put_str(text, money_invoices_text_of(invoices, member->ref, INVOICES_FIELD_SUPPLIER));
        return;
    }
    if (member->kind == BOOKS_MEMBER_REQUEST) {
        core_buf_put_str(text, core_str_from_cstr("request "));
        core_buf_put_u64(text, member->ref);
        return;
    }
    view_export_put_reason(explaining, member);
}

static void view_export_put_match(view_export_explaining *explaining, uint32_t match) {
    const recon_member **members = explaining->reads->scratch->members;
    size_t count = recon_members_of(explaining->reads->matches, match, members, RECON_MATCH_MEMBERS_MAX);
    for (size_t place = 0; place < count; place++) {
        uint8_t kind = members[place]->kind;
        if (kind != BOOKS_MEMBER_INVOICE && kind != BOOKS_MEMBER_REQUEST && kind != BOOKS_MEMBER_REASON) continue;
        if (explaining->joined) core_buf_put_str(explaining->text, core_str_from_cstr(" + "));
        explaining->joined = true;
        view_export_put_member(explaining, members[place]);
    }
}

void view_export_explain(core_buf_t *text, const view_export_inputs *reads, recon_ref subject) {
    view_export_explaining explaining = {.text = text, .reads = reads, .subject = subject};
    uint32_t *matches = reads->scratch->matches;
    size_t count = recon_matches_of(reads->matches, subject, matches, RECON_MATCH_MEMBERS_MAX);
    for (size_t place = 0; place < count; place++) {
        const recon_match *record = recon_match_of(reads->matches, matches[place]);
        if (record == NULL || (record->flags & RECON_MATCH_DISSOLVED) != 0u) continue;
        view_export_put_match(&explaining, matches[place]);
    }
}
