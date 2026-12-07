#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/money/invoices/watch/tests/watch_fuzz.h"

enum {
    MICROS = 1000000,
    OFFSET_S = 7200,
    WORD = 64,
    AFTER_DAYS = 14,
    WINDOW_DAYS = 60,
    NUMBER_SLOT = 2,
    BUILT_MAX = 48,
    TITLE_LAST_CONTROL = 0x1F,
    TITLE_DELETE = 0x7F
};

static const char lead[] = "Unpaid invoice ";

static bool state_read(const money_invoices_record *record) {
    if (record->verdict == MONEY_INVOICES_VERDICT_NOT_INVOICE) return false;
    if (record->verdict == MONEY_INVOICES_VERDICT_INVOICE || record->corrected != 0) return true;
    return record->reader_state == INVOICES_READ;
}

static int64_t due_of(const money_invoices_record *record) {
    int64_t due;
    if (record->due_day != 0) return record->due_day;
    if (record->issued_day == 0) return 0;
    due = (int64_t)record->issued_day + AFTER_DAYS;
    return due > INT32_MAX ? INT32_MAX : due;
}

static bool dates_hold(const money_invoices_record *record, int32_t today) {
    int64_t due = due_of(record);
    int32_t found = eutime_local_day(record->seen_utc, OFFSET_S);
    if (!state_read(record)) return false;
    if (record->kind != INVOICES_KIND_INVOICE && record->kind != INVOICES_KIND_DEBIT_NOTE) return false;
    if (due == 0 || today <= due) return false;
    return due >= found && today <= due + WINDOW_DAYS;
}

static bool paid_or_asked(const model_world *world, const money_invoices_record *record) {
    const money_ledger_shared_record *entry;
    money_bank_request_status status;
    if (record->paid_by == INVOICES_PAID_ELSEWHERE) return true;
    if (record->paid_by == INVOICES_PAID_BY_REQUEST) {
        status = money_bank_request_state(world->bank, record->paid_ref, NULL);
        if (status == MONEY_BANK_REQUESTED || status == MONEY_BANK_PAID) return true;
    }
    if (record->paid_by == INVOICES_PAID_BY_LEDGER) {
        entry = money_ledger_shared_entry(world->ledger, record->paid_ref);
        if (entry != NULL && (entry->flags & LEDGER_SHARED_FLAG_VOIDED) == 0) return true;
    }
    return (record->flags & INVOICES_FLAG_PRINTED_PAID) != 0;
}

static bool bit_on(const watch_raises *raises, uint32_t invoice) {
    uint32_t bit = invoice - 1u;
    return ((raises->raised[bit / WORD] >> (bit % WORD)) & 1u) != 0u;
}

static bool pending_on(const watch_raises *raises, uint32_t invoice) {
    for (uint32_t slot = 0; slot < WATCH_PENDING_CAP; slot++) {
        const watch_pending *pending = &raises->pending[slot];
        if (pending->used != 0 && pending->kind == INVOICES_NOTIFY_UNPAID && pending->invoice == invoice) return true;
    }
    return false;
}

static bool room(const watch_raises *raises) {
    for (uint32_t slot = 0; slot < WATCH_PENDING_CAP; slot++) {
        if (raises->pending[slot].used == 0) return true;
    }
    return false;
}

static bool due_now(const model_world *world, uint32_t invoice, int32_t today) {
    const money_invoices_record *record = &world->invoices->records[invoice - 1u];
    if (!dates_hold(record, today) || bit_on(world->raises, invoice) || pending_on(world->raises, invoice)) return false;
    return !paid_or_asked(world, record);
}

static uint32_t number_of(const model_world *world, uint32_t invoice, const char **text) {
    const money_invoices_text *ref = &world->invoices->records[invoice - 1u].text[NUMBER_SLOT];
    *text = NULL;
    if (ref->length == 0 || ref->offset > MONEY_INVOICES_POOL_BYTES) return 0;
    if (ref->length > MONEY_INVOICES_POOL_BYTES - ref->offset) return 0;
    *text = (const char *)world->invoices->pool + ref->offset;
    return ref->length;
}

static uint32_t built_title(const model_world *world, uint32_t invoice, char built[BUILT_MAX]) {
    const char *number = NULL;
    uint32_t length = number_of(world, invoice, &number);
    uint32_t used = (uint32_t)strlen(lead);
    memcpy(built, lead, used);
    if (length == 0) return used + (uint32_t)snprintf(built + used, BUILT_MAX - used, "#%u", invoice);
    length = length < BUILT_MAX - used ? length : BUILT_MAX - used;
    memcpy(built + used, number, length);
    return used + length;
}

static uint32_t cut_of(const char *built, uint32_t length) {
    uint32_t taken = 0;
    while (taken < length) {
        uint32_t step = (uint32_t)json_utf8_seq_len((const unsigned char *)built + taken, length - taken);
        step = step == 0 ? 1u : step;
        if (taken + step > MODEL_TITLE_MAX) break;
        taken += step;
    }
    return taken;
}

static bool title_good(const char *title, uint32_t length) {
    const unsigned char *bytes = (const unsigned char *)title;
    uint32_t place = 0;
    if (length == 0) return false;
    while (place < length) {
        uint32_t step = (uint32_t)json_utf8_seq_len(bytes + place, length - place);
        if (bytes[place] <= TITLE_LAST_CONTROL || bytes[place] == TITLE_DELETE || step == 0) return false;
        place += step;
    }
    return true;
}

static model_raise raise_of(const model_world *world, uint32_t invoice) {
    model_raise raise;
    char built[BUILT_MAX];
    uint32_t cut = cut_of(built, built_title(world, invoice, built));
    const char *zero = memchr(built, 0, cut);
    uint32_t kept = zero == NULL ? cut : (uint32_t)(zero - built);
    memset(&raise, 0, sizeof raise);
    for (uint32_t place = kept; place < cut; place++) {
        if (built[place] != 0) return raise;
    }
    if (!title_good(built, kept)) return raise;
    raise.raised = true;
    raise.invoice = invoice;
    raise.amount_cents = money_invoices_gross_cents(world->invoices, invoice);
    memcpy(raise.title, built, kept);
    raise.title_bytes = kept;
    return raise;
}

model_raise watch_model_tick(const model_world *world, int64_t time_us) {
    model_raise none;
    int64_t now_s;
    int32_t today;
    uint32_t used = world->invoices->n_records < WATCH_INVOICES_CAP ? world->invoices->n_records : WATCH_INVOICES_CAP;
    memset(&none, 0, sizeof none);
    if (time_us == INT64_MIN || time_us < MICROS || !room(world->raises)) return none;
    now_s = time_us / MICROS;
    if (now_s > (int64_t)UINT32_MAX) return none;
    today = eutime_local_day(now_s, OFFSET_S);
    for (uint32_t invoice = 1; invoice <= used; invoice++) {
        if (due_now(world, invoice, today)) return raise_of(world, invoice);
    }
    return none;
}

model_raise watch_model_refusal(const model_world *world, const ev_step_refused *refusal) {
    model_raise answer;
    memset(&answer, 0, sizeof answer);
    if (refusal->origin_seq == 0 || refusal->origin_system != world->system) return answer;
    for (uint32_t slot = 0; slot < WATCH_PENDING_CAP; slot++) {
        const watch_pending *pending = &world->raises->pending[slot];
        if (pending->used == 0 || pending->seq != refusal->origin_seq || pending->kind != INVOICES_NOTIFY_UNPAID) continue;
        if (pending->invoice < 1u || pending->invoice > WATCH_INVOICES_CAP) continue;
        answer.raised = true;
        answer.invoice = pending->invoice;
        return answer;
    }
    return answer;
}
