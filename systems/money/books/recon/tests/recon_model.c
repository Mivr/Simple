#include <string.h>

#include "systems/money/books/recon/tests/recon_model.h"

enum { MATCH_ID_CAP = 16384, MEMBER_CAP = 40960, LINE_CAP = 16384, ENTRY_CAP = 6144, INVOICE_CAP = 8192 };
enum { REQUEST_CAP = 2048 };

static const int64_t AMOUNT_EDGE = 10000000000;

void recon_model_reset(model_book *book, uint32_t pool_used) {
    memset(book, 0, sizeof *book);
    book->pool_used = pool_used;
}

bool model_add_checked(int64_t base, int64_t amount, int64_t *sum) {
    if (amount > 0 && base > INT64_MAX - amount) return false;
    if (amount < 0 && base < INT64_MIN - amount) return false;
    *sum = base + amount;
    return true;
}

int64_t model_add_saturated(int64_t base, int64_t amount) {
    int64_t sum = 0;
    if (model_add_checked(base, amount, &sum)) return sum;
    return amount > 0 ? INT64_MAX : INT64_MIN;
}

static uint32_t subject_cap(uint8_t kind) {
    switch (kind) {
    case BOOKS_MEMBER_LINE: return LINE_CAP;
    case BOOKS_MEMBER_CASH: return ENTRY_CAP;
    case BOOKS_MEMBER_INVOICE: return INVOICE_CAP;
    case BOOKS_MEMBER_REQUEST: return REQUEST_CAP;
    default: return 0;
    }
}

const model_match *model_match_of(const model_book *book, uint32_t match) {
    if (match == 0 || match > book->n_matches) return NULL;
    return &book->matches[match - 1u];
}

static model_subject *subject_of(model_book *book, uint8_t kind, uint32_t ref) {
    for (uint32_t position = 0; position < book->n_subjects; position++) {
        if (book->subjects[position].kind == kind && book->subjects[position].ref == ref) {
            return &book->subjects[position];
        }
    }
    if (book->n_subjects >= MODEL_SUBJECTS) return NULL;
    book->subjects[book->n_subjects] = (model_subject){.ref = ref, .kind = kind, .sum = 0};
    return &book->subjects[book->n_subjects++];
}

int64_t model_allocated(const model_book *book, uint8_t kind, uint32_t ref) {
    for (uint32_t position = 0; position < book->n_subjects; position++) {
        if (book->subjects[position].kind == kind && book->subjects[position].ref == ref) {
            return book->subjects[position].sum;
        }
    }
    return 0;
}

static void allocate(model_book *book, uint8_t kind, uint32_t ref, int64_t amount) {
    model_subject *subject;
    if (ref == 0 || ref > subject_cap(kind)) return;
    subject = subject_of(book, kind, ref);
    if (subject != NULL) subject->sum = model_add_saturated(subject->sum, amount);
}

static bool unbalanced_live(const model_match *match) {
    return match != NULL && !match->dissolved && match->members > 0 && match->sum != 0;
}

uint32_t model_unbalanced(const model_book *book, uint8_t kind, uint32_t ref) {
    uint32_t count = 0;
    for (uint32_t position = 0; position < book->n_members; position++) {
        const model_member *member = &book->members[position];
        if (member->kind != kind || member->ref != ref) continue;
        if (unbalanced_live(model_match_of(book, member->match))) count++;
    }
    return count;
}

uint32_t model_month_unbalanced(const model_book *book, int32_t month) {
    uint32_t count = 0;
    for (uint32_t match = 1; match <= book->n_matches; match++) {
        if (book->matches[match - 1u].month == month && unbalanced_live(&book->matches[match - 1u])) count++;
    }
    return count;
}

bool recon_model_same(const model_member *held, const books_recon_member_added *member) {
    if (held->kind != member->kind) return false;
    if (member->kind != BOOKS_MEMBER_REASON) return held->ref == member->ref;
    return held->reason == member->reason && held->night == member->night && held->payee == member->payee;
}

static bool holds(const model_book *book, const books_recon_member_added *member) {
    if (model_match_of(book, member->match) == NULL) return false;
    for (uint32_t position = 0; position < book->n_members; position++) {
        const model_member *held = &book->members[position];
        if (held->match == member->match && recon_model_same(held, member)) return true;
    }
    return false;
}

static bool money(uint8_t kind) {
    return kind == BOOKS_MEMBER_LINE || kind == BOOKS_MEMBER_CASH;
}

static bool subject_ok(const books_recon_member_added *member) {
    if (member->kind < BOOKS_MEMBER_LINE || member->kind > BOOKS_MEMBER_REASON) return false;
    if (member->amount_cents > AMOUNT_EDGE || member->amount_cents < -AMOUNT_EDGE) return false;
    if (member->kind == BOOKS_MEMBER_REASON) return true;
    return member->ref != 0 && member->ref <= subject_cap(member->kind);
}

static bool sums_fit(const model_book *book, const books_recon_member_added *member, const model_match *match) {
    int64_t sum = 0;
    if (match != NULL && !model_add_checked(match->sum, member->amount_cents, &sum)) return false;
    return model_add_checked(model_allocated(book, member->kind, member->ref), member->amount_cents, &sum);
}

static bool placeable(const model_book *book, const books_recon_member_added *member) {
    const model_match *match = model_match_of(book, member->match);
    if (!subject_ok(member) || book->n_members >= MEMBER_CAP) return false;
    if (member->match == book->n_matches + 1u) {
        if (book->n_matches >= MATCH_ID_CAP || !money(member->kind)) return false;
        return fuzz_month_first(member->night) != 0 && sums_fit(book, member, NULL);
    }
    if (match == NULL || match->dissolved || match->members >= MODEL_MATCH_MEMBERS) return false;
    return sums_fit(book, member, match);
}

static void count_refused(model_book *book) {
    book->n_refused++;
}

static void keep_text(model_book *book, model_match *match, uint8_t field, model_text told) {
    uint32_t slot = field - 1u;
    if (match->text_state[slot] == MODEL_TEXT_STORED) return;
    if (told.length > MODEL_TEXT_MAX || told.bytes == NULL) {
        count_refused(book);
        return;
    }
    if (MODEL_POOL_BYTES - book->pool_used < told.length) {
        count_refused(book);
        return;
    }
    memcpy(match->text[slot], told.bytes, told.length);
    match->text_length[slot] = (uint8_t)told.length;
    match->text_state[slot] = MODEL_TEXT_STORED;
    book->pool_used += told.length;
}

typedef struct model_told {
    uint32_t match;
    uint32_t length;
    uint8_t field;
    uint8_t missing;
} model_told;

static void keep_told(model_book *book, const model_told *told, model_text tail) {
    model_match *record = &book->matches[told->match - 1u];
    model_text text = {.bytes = tail.bytes, .length = told->length};
    if (record->text_state[told->field - 1u] == MODEL_TEXT_STORED) return;
    if (told->length == 0) {
        if (told->missing != 0) record->text_state[told->field - 1u] = MODEL_TEXT_MISSING;
        return;
    }
    if (tail.length < told->length) text.bytes = NULL;
    keep_text(book, record, told->field, text);
}

static void open_match(model_book *book, const books_recon_member_added *member) {
    model_match *match = &book->matches[book->n_matches];
    memset(match, 0, sizeof *match);
    match->month = fuzz_month_first(member->night);
    match->person = member->person;
    book->n_matches++;
}

static void append(model_book *book, const books_recon_member_added *member) {
    model_member *kept = &book->members[book->n_members++];
    model_match *match = &book->matches[member->match - 1u];
    *kept = (model_member){.match = member->match, .ref = member->ref, .night = member->night,
                           .payee = member->payee, .person = member->person, .amount = member->amount_cents,
                           .kind = member->kind, .reason = member->reason, .undocumented = member->undocumented,
                           .note_len = member->note_len};
    match->members++;
    match->sum = model_add_saturated(match->sum, member->amount_cents);
    allocate(book, member->kind, member->ref, member->amount_cents);
}

bool model_fold_member(model_book *book, const books_recon_member_added *member, model_text tail) {
    model_told told = {.match = member->match, .length = member->note_len, .field = BOOKS_RECON_TEXT_NOTE,
                       .missing = member->text_missing};
    if (holds(book, member)) return true;
    if (!placeable(book, member)) {
        book->n_rejected++;
        return true;
    }
    if (book->n_members >= MODEL_MEMBERS) return false;
    if (member->match == book->n_matches + 1u) {
        if (book->n_matches >= MODEL_MATCHES) return false;
        open_match(book, member);
    }
    append(book, member);
    keep_told(book, &told, tail);
    return true;
}

bool model_fold_dissolved(model_book *book, const books_recon_dissolved *dissolved, model_text tail) {
    model_told told = {.match = dissolved->match, .length = dissolved->reason_len, .field = BOOKS_RECON_TEXT_DISSOLVE,
                       .missing = dissolved->text_missing};
    model_match *match;
    if (model_match_of(book, dissolved->match) == NULL) {
        book->n_rejected++;
        return true;
    }
    match = &book->matches[dissolved->match - 1u];
    if (match->dissolved) return true;
    match->dissolved = true;
    match->dissolved_by = dissolved->person;
    for (uint32_t position = 0; position < book->n_members; position++) {
        const model_member *member = &book->members[position];
        if (member->match != dissolved->match || member->amount == INT64_MIN) continue;
        allocate(book, member->kind, member->ref, -member->amount);
    }
    keep_told(book, &told, tail);
    return true;
}

bool model_fold_text(model_book *book, const books_recon_text_set *text_set, model_text tail) {
    model_told told = {.match = text_set->match, .length = text_set->text_bytes, .field = text_set->field,
                       .missing = 0};
    bool field_ok = text_set->field == BOOKS_RECON_TEXT_NOTE || text_set->field == BOOKS_RECON_TEXT_DISSOLVE;
    if (model_match_of(book, text_set->match) == NULL || !field_ok || text_set->text_bytes == 0) {
        count_refused(book);
        return true;
    }
    keep_told(book, &told, tail);
    return true;
}

void recon_model_fold_rejected(model_book *book) {
    book->n_rejected++;
}
