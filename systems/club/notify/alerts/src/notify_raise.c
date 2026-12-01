#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/notify/alerts/src/notify_internal.h"

enum { NOTIFY_CONTROL_LAST = 0x1F, NOTIFY_DELETE = 0x7F, NOTIFY_KIND_SHIFT = 8 };

typedef struct {
    uint16_t kind;
    const char *words;
    const char *subject_words;
} notify_kind_row_t;

static const notify_kind_row_t notify_kind_rows[] = {
    {NOTIFY_KIND_PAYMENT_OVERDUE, "payment overdue", "payment request"},
    {NOTIFY_KIND_CARD_GAP, "card income gap", "night"},
    {NOTIFY_KIND_ADAPTER_FAILING, "adapter failing", "adapter"},
    {NOTIFY_KIND_INVOICE_UNPAID, "invoice unpaid", "invoice"},
    {NOTIFY_KIND_STATEMENT_MISSING, "statement missing", "account"},
    {NOTIFY_KIND_FISCAL_MISSING, "fiscal reports missing", "device"},
    {NOTIFY_KIND_UNMATCHED, "unmatched money", "month"},
    {NOTIFY_KIND_MONTH_OPEN, "month not closed", "month"},
    {NOTIFY_KIND_CLOSED_CHANGED, "closed month changed", "month"},
    {NOTIFY_KIND_LABOUR_FINDING, "labour rule broken", "person"},
    {NOTIFY_KIND_SCHEDULE_UNAPPROVED, "schedule not approved", "month"},
    {NOTIFY_KIND_COVERAGE, "staffing rule failed", "night"},
};

static const notify_kind_row_t *kind_row(uint16_t kind) {
    size_t position;
    for (position = 0; position < sizeof notify_kind_rows / sizeof notify_kind_rows[0]; position++) {
        if (notify_kind_rows[position].kind == kind) return &notify_kind_rows[position];
    }
    return NULL;
}

static core_str_t no_words(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

bool notify_kind_known(uint16_t kind) {
    return kind_row(kind) != NULL;
}

core_str_t notify_kind_words(uint16_t kind) {
    const notify_kind_row_t *row = kind_row(kind);
    return row == NULL ? no_words() : core_str_from_cstr(row->words);
}

core_str_t notify_subject_words(uint16_t kind) {
    const notify_kind_row_t *row = kind_row(kind);
    return row == NULL ? no_words() : core_str_from_cstr(row->subject_words);
}

static bool printable_utf8(const char *text, size_t length) {
    const unsigned char *bytes = (const unsigned char *)text;
    size_t position = 0;
    while (position < length) {
        size_t sequence;
        if (bytes[position] <= NOTIFY_CONTROL_LAST || bytes[position] == NOTIFY_DELETE) return false;
        sequence = json_utf8_seq_len(bytes + position, length - position);
        if (sequence == 0) return false;
        position += sequence;
    }
    return true;
}

static bool title_ok(const char title[NOTIFY_TITLE_BYTES]) {
    const char *zero = memchr(title, 0, NOTIFY_TITLE_BYTES);
    size_t length = zero == NULL ? NOTIFY_TITLE_BYTES : (size_t)(zero - title);
    if (length == 0) return false;
    if (!notify_all_zero(title + length, NOTIFY_TITLE_BYTES - length)) return false;
    return printable_utf8(title, length);
}

bool notify_raise_ok(const notify_raise_t *raise) {
    if (raise == NULL || !notify_kind_known(raise->kind)) return false;
    if (raise->subsystem != (raise->kind >> NOTIFY_KIND_SHIFT)) return false;
    if (!notify_all_zero(raise->reserved, sizeof raise->reserved)) return false;
    if (raise->night < 0 || raise->raised_utc == 0) return false;
    if (notify_all_zero(raise->subject, sizeof raise->subject)) return false;
    return title_ok(raise->title);
}

static size_t title_cut(core_str_t title) {
    const unsigned char *bytes = (const unsigned char *)title.ptr;
    size_t taken = 0;
    while (taken < title.len) {
        size_t sequence = json_utf8_seq_len(bytes + taken, title.len - taken);
        if (sequence == 0) sequence = 1;
        if (taken + sequence > NOTIFY_TITLE_BYTES) break;
        taken += sequence;
    }
    return taken;
}

static void raise_fill(notify_raise_t *raise, uint16_t kind, int32_t night, uint32_t raised_utc,
                       const uint8_t subject[CLUB_ID_BYTES], int64_t amount_cents) {
    memset(raise, 0, sizeof *raise);
    raise->kind = kind;
    raise->subsystem = (uint8_t)(kind >> NOTIFY_KIND_SHIFT);
    raise->night = night;
    raise->raised_utc = raised_utc;
    memcpy(raise->subject, subject, CLUB_ID_BYTES);
    raise->amount_cents = amount_cents;
}

bool notify_raise_make(ev_t *out, uint16_t kind, int32_t night, uint32_t raised_utc,
                       const uint8_t subject[CLUB_ID_BYTES], int64_t amount_cents, core_str_t title) {
    notify_raise_t raise;
    ev_t event;
    if (out == NULL || subject == NULL) return false;
    raise_fill(&raise, kind, night, raised_utc, subject, amount_cents);
    if (title.ptr != NULL) memcpy(raise.title, title.ptr, title_cut(title));
    if (!notify_raise_ok(&raise)) return false;
    if (!ev_put(&event, notify_row(NOTIFY_RAISE), &raise, sizeof raise)) return false;
    *out = event;
    return true;
}
