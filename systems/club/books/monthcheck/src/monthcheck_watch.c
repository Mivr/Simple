#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/monthcheck/src/monthcheck_internal.h"
#include "systems/club/notify/alerts/alerts.h"

enum {
    MONTH_TEXT_BYTES = 8,
    NUMBER_DIGITS = 3,
    DECIMAL = 10,
    BYTE_BITS = 8,
    MONTH_BYTES = 4,
    CLOSES_AT = 4,
    DUE_STATEMENTS = 2,
    DUE_FISCAL = 7,
    DUE_UNMATCHED = 8,
    DUE_MONTH_OPEN = 10
};

typedef struct {
    monthcheck_inputs_t inputs;
    const notify_slice_t *notify;
    const ev_t *tick;
    rx_emit_t *out;
    uint32_t now_utc;
    int32_t today;
    int32_t first_month;
    monthcheck_scope_t scope;
} watch_t;

typedef struct {
    char text[NOTIFY_TITLE_BYTES];
    size_t len;
} title_t;

static void title_add(title_t *title, const char *text, size_t len) {
    size_t room = sizeof title->text - title->len;
    size_t taken = len < room ? len : room;
    memcpy(title->text + title->len, text, taken);
    title->len += taken;
}

static void title_word(title_t *title, const char *word) {
    title_add(title, word, strlen(word));
}

static void title_number(title_t *title, uint32_t number) {
    char digits[NUMBER_DIGITS];
    size_t count = 0;
    do {
        digits[NUMBER_DIGITS - 1u - count] = (char)('0' + number % DECIMAL);
        number /= DECIMAL;
        count++;
    } while (number != 0 && count < NUMBER_DIGITS);
    title_add(title, digits + NUMBER_DIGITS - count, count);
}

static void title_month(title_t *title, int32_t month) {
    char text[MONTH_TEXT_BYTES];
    size_t len = eutime_month_to_text(month, text, sizeof text);
    title_add(title, text, len);
}

static void subject_month(uint8_t subject[CLUB_ID_BYTES], size_t offset, int32_t month) {
    uint32_t bits = (uint32_t)month;
    size_t index;
    for (index = 0; index < MONTH_BYTES; index++) subject[offset + index] = (uint8_t)(bits >> (BYTE_BITS * index));
}

static bool raise(watch_t *watch, uint16_t kind, const uint8_t subject[CLUB_ID_BYTES], int64_t amount_cents,
                  const title_t *title) {
    core_str_t text = {title->text, title->len};
    ev_t event;
    if (!notify_raise_make(&event, kind, 0, watch->now_utc, subject, amount_cents, text)) return true;
    event.h.corr = watch->tick->h.corr;
    event.h.mono_ms = watch->tick->h.mono_ms;
    if (watch->out->ev != NULL && watch->out->n < watch->out->cap) {
        watch->out->ev[watch->out->n++] = event;
    } else if (watch->out->n <= watch->out->cap && watch->out->cap < UINT8_MAX) {
        watch->out->n = (uint8_t)(watch->out->cap + 1u);
    }
    return true;
}

static bool raise_numbered(watch_t *watch, uint16_t kind, const char *lead, uint8_t number) {
    uint8_t subject[CLUB_ID_BYTES];
    title_t title;
    memset(subject, 0, sizeof subject);
    memset(&title, 0, sizeof title);
    subject[0] = number;
    subject_month(subject, 1, watch->scope.month);
    title_word(&title, lead);
    title_number(&title, number);
    title_word(&title, " ");
    title_month(&title, watch->scope.month);
    return raise(watch, kind, subject, 0, &title);
}

static bool numbered_raised(const watch_t *watch, uint16_t kind, uint8_t number) {
    uint8_t subject[CLUB_ID_BYTES];
    memset(subject, 0, sizeof subject);
    subject[0] = number;
    subject_month(subject, 1, watch->scope.month);
    return notify_raised(watch->notify, kind, subject);
}

static bool rule_statements(watch_t *watch) {
    monthcheck_item_t gap;
    uint8_t account;
    if (watch->today < watch->scope.next_month + DUE_STATEMENTS) return false;
    if (monthcheck_waived(&watch->scope, MONTHEND_ITEM_STATEMENTS, 0, 0)) return false;
    for (account = 1; bankbook_account(watch->inputs.bankbook, account) != NULL; account++) {
        if (numbered_raised(watch, NOTIFY_KIND_STATEMENT_MISSING, account)) continue;
        if (!monthcheck_account_failing(&watch->scope, account, &gap)) continue;
        if (monthcheck_waived(&watch->scope, MONTHEND_ITEM_STATEMENTS, account, MONTHEND_REPORT_BOTH)) continue;
        return raise_numbered(watch, NOTIFY_KIND_STATEMENT_MISSING, "Statement ", account);
    }
    return false;
}

static bool rule_fiscal(watch_t *watch) {
    monthcheck_item_t gap;
    bool waiver_used = false;
    uint8_t device;
    if (watch->today < watch->scope.next_month + DUE_FISCAL) return false;
    if (monthcheck_waived(&watch->scope, MONTHEND_ITEM_FISCAL, 0, 0)) return false;
    for (device = 1; fiscal_device(watch->inputs.fiscal, device) != NULL; device++) {
        if (numbered_raised(watch, NOTIFY_KIND_FISCAL_MISSING, device)) continue;
        if (!monthcheck_device_failing(&watch->scope, device, &waiver_used, &gap)) continue;
        return raise_numbered(watch, NOTIFY_KIND_FISCAL_MISSING, "Fiscal ", device);
    }
    return false;
}

static bool month_raised(const watch_t *watch, uint16_t kind, int32_t month, uint8_t closes) {
    uint8_t subject[CLUB_ID_BYTES];
    memset(subject, 0, sizeof subject);
    subject_month(subject, 0, month);
    subject[CLOSES_AT] = closes;
    return notify_raised(watch->notify, kind, subject);
}

static bool raise_month(watch_t *watch, uint16_t kind, int32_t month, uint8_t closes, int64_t amount_cents,
                        const char *lead, const char *tail) {
    uint8_t subject[CLUB_ID_BYTES];
    title_t title;
    memset(subject, 0, sizeof subject);
    memset(&title, 0, sizeof title);
    subject_month(subject, 0, month);
    subject[CLOSES_AT] = closes;
    title_word(&title, lead);
    title_month(&title, month);
    title_word(&title, tail);
    return raise(watch, kind, subject, amount_cents, &title);
}

static bool money_open(const watch_t *watch) {
    monthcheck_item_t matched, cash;
    memset(&matched, 0, sizeof matched);
    memset(&cash, 0, sizeof cash);
    if (!monthcheck_item_matched(&watch->scope, &matched) || !monthcheck_item_cash(&watch->scope, &cash)) return false;
    if (cash.state == MONTHCHECK_OPEN) return true;
    return matched.state == MONTHCHECK_OPEN && matched.code != MONTHCHECK_CODE_NO_ACCOUNT;
}

static bool rule_unmatched(watch_t *watch) {
    recon_open_t open;
    int32_t month = watch->scope.month;
    if (watch->today < watch->scope.next_month + DUE_UNMATCHED) return false;
    if (month_raised(watch, NOTIFY_KIND_UNMATCHED, month, 0) || !money_open(watch)) return false;
    if (!recon_month_open_money(watch->inputs.recon, watch->inputs.bankbook, watch->inputs.ledger, month, &open)) {
        return false;
    }
    return raise_month(watch, NOTIFY_KIND_UNMATCHED, month, 0, open.lines_cents + open.entries_cents,
                       "Unmatched money ", "");
}

static bool rule_month_open(watch_t *watch) {
    int32_t month = watch->scope.month;
    if (watch->today < watch->scope.next_month + DUE_MONTH_OPEN) return false;
    if (month_raised(watch, NOTIFY_KIND_MONTH_OPEN, month, 0) || monthcheck_month_closed(&watch->scope)) return false;
    return raise_month(watch, NOTIFY_KIND_MONTH_OPEN, month, 0, 0, "Month ", " not closed");
}

static bool rule_changed_month(watch_t *watch, int32_t month) {
    monthcheck_scope_t scope;
    const monthend_month_t *row = monthend_month(watch->inputs.monthend, month);
    if (row == NULL || row->state != MONTHEND_STATE_CLOSED) return false;
    if (month_raised(watch, NOTIFY_KIND_CLOSED_CHANGED, month, row->closes)) return false;
    if (!monthcheck_scope_of(&watch->inputs, month, &scope) || !monthcheck_changed(&scope)) return false;
    return raise_month(watch, NOTIFY_KIND_CLOSED_CHANGED, month, row->closes, 0, "Closed month ", " changed");
}

static bool rule_changed(watch_t *watch) {
    int32_t month = watch->scope.month;
    size_t step;
    for (step = 0; step < MONTHCHECK_CHANGED_MONTHS; step++) {
        if (rule_changed_month(watch, month)) return true;
        month = eutime_month_first(month - 1);
        if (month < MONTHEND_DAY_MIN) return false;
    }
    return false;
}

static bool books_started(const watch_t *watch) {
    return watch->first_month == 0 || watch->scope.month >= watch->first_month;
}

static bool run_rules(watch_t *watch) {
    if (books_started(watch) &&
        (rule_statements(watch) || rule_fiscal(watch) || rule_unmatched(watch) || rule_month_open(watch))) {
        return true;
    }
    return rule_changed(watch);
}

static const ev_type_t *tick_row(void) {
    size_t row;
    for (row = 0; row < club_root_n_types; row++) {
        if (club_root_types[row].id == CLUB_TICK) return &club_root_types[row];
    }
    return NULL;
}

static bool tick_now(const ev_t *event, uint32_t *now_utc) {
    club_tick_t tick;
    const ev_type_t *row = tick_row();
    if (row == NULL || !ev_get(event, row, &tick, sizeof tick)) return false;
    if (tick.now_utc <= 0 || tick.now_utc > (int64_t)UINT32_MAX) return false;
    *now_utc = (uint32_t)tick.now_utc;
    return true;
}

static bool bind(watch_t *watch, const void *const *slices) {
    size_t position;
    for (position = 0; position < MONTHCHECK_READ_SLICES; position++) {
        if (slices[position] == NULL) return false;
    }
    watch->inputs.monthend = slices[0];
    watch->inputs.bankbook = slices[1];
    watch->inputs.recon = slices[2];
    watch->inputs.fiscal = slices[3];
    watch->inputs.ledger = slices[4];
    watch->inputs.invoices = slices[5];
    watch->inputs.invoice_texts = slices[6];
    watch->inputs.sales = slices[7];
    watch->inputs.shifts = slices[8];
    watch->inputs.calendar = slices[9];
    watch->notify = slices[10];
    return true;
}

static bool prepare(watch_t *watch, const void *const *slices, const ev_t *event, rx_emit_t *out) {
    int32_t this_month;
    memset(watch, 0, sizeof *watch);
    if (slices == NULL || event == NULL || out == NULL || !bind(watch, slices)) return false;
    if (!tick_now(event, &watch->now_utc)) return false;
    watch->tick = event;
    watch->out = out;
    watch->today = eutime_local_day(watch->now_utc, CLUB_UTC_OFFSET_S);
    if (watch->today <= 0) return false;
    this_month = eutime_month_first(watch->today);
    watch->first_month = monthcheck_first_month(&watch->inputs);
    return monthcheck_scope_of(&watch->inputs, eutime_month_first(this_month - 1), &watch->scope);
}

void monthcheck_watch(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    watch_t watch;
    if (prepare(&watch, slices, event, out) && run_rules(&watch)) return;
}
