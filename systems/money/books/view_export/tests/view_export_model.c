#include "systems/money/books/view_export/tests/view_export_model.h"

#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"

enum { SECONDS_DAY = 86400, SECONDS_HOUR = 3600, SECONDS_MINUTE = 60 };

static char reply_bytes[MODEL_TEXT_BYTES];

static const char broken_text[] = "the month-end tools are not available.\n";

void model_put_str(model_text *out, core_str_t text) {
    size_t length = text.len;
    if (text.ptr == NULL || length == 0u) return;
    if (out->used + length > out->cap) {
        out->overflow = true;
        length = out->cap - out->used;
    }
    memcpy(out->text + out->used, text.ptr, length);
    out->used += length;
}

void view_export_model_put(model_text *out, const char *text) {
    model_put_str(out, core_str_from_cstr(text));
}

void model_put_number(model_text *out, uint64_t value) {
    char shown[24];
    (void)snprintf(shown, sizeof shown, "%llu", (unsigned long long)value);
    view_export_model_put(out, shown);
}

void view_export_model_put_cents(model_text *out, int64_t cents) {
    char shown[40];
    uint64_t magnitude = cents < 0 ? (uint64_t)0 - (uint64_t)cents : (uint64_t)cents;
    (void)snprintf(shown, sizeof shown, "%s%llu.%02u", cents < 0 ? "-" : "", (unsigned long long)(magnitude / 100u),
                   (unsigned)(magnitude % 100u));
    view_export_model_put(out, shown);
}

void view_export_model_put_euro(model_text *out, int64_t cents) {
    view_export_model_put_cents(out, cents);
    view_export_model_put(out, " EUR");
}

static int32_t held_day(int64_t day) {
    if (day < WORDS_FIRST_DAY) return WORDS_FIRST_DAY;
    return day > WORDS_LAST_DAY ? WORDS_LAST_DAY : (int32_t)day;
}

void model_put_day(model_text *out, int64_t day) {
    char shown[16];
    size_t length = eutime_day_to_text(held_day(day), shown, sizeof shown);
    model_put_str(out, (core_str_t){shown, length});
}

void view_export_model_put_month(model_text *out, int64_t day) {
    char shown[16];
    size_t length = eutime_month_to_text(eutime_month_first(held_day(day)), shown, sizeof shown);
    model_put_str(out, (core_str_t){shown, length});
}

void model_put_clock(model_text *out, int64_t utc) {
    int64_t last = ((int64_t)WORDS_LAST_DAY + 1) * SECONDS_DAY - 1;
    int64_t held = utc < 0 ? 0 : (utc > last ? last : utc);
    int64_t local = held + eutime_offset_s(held, VIEW_EXPORT_UTC_OFFSET_S);
    int64_t second = (local % SECONDS_DAY + SECONDS_DAY) % SECONDS_DAY;
    char shown[8];
    (void)snprintf(shown, sizeof shown, "%02d:%02d", (int)(second / SECONDS_HOUR), (int)(second % SECONDS_HOUR / SECONDS_MINUTE));
    view_export_model_put(out, shown);
}

void view_export_model_put_count(model_text *out, uint64_t count, const char *one, const char *many) {
    model_put_number(out, count);
    view_export_model_put(out, " ");
    view_export_model_put(out, count == 1u ? one : many);
}

void model_put_account(model_text *out, const model_state *state, uint32_t account) {
    core_str_t label = {NULL, 0};
    bankbook_account_label(state->book, account, &label);
    if (label.ptr != NULL && label.len > 0u) {
        model_put_str(out, label);
        return;
    }
    view_export_model_put(out, "account ");
    model_put_number(out, account);
}

void model_put_device(model_text *out, const model_state *state, uint8_t device) {
    core_str_t label = fiscal_device_label(state->fiscal, device);
    if (label.ptr != NULL && label.len > 0u) {
        model_put_str(out, label);
        return;
    }
    view_export_model_put(out, "device ");
    model_put_number(out, device);
}

const char *model_kind_word(uint8_t kind) {
    return kind == BOOKS_REPORT_VAT ? "vat" : "payments";
}

const char *model_register_word(uint8_t register_kind) {
    static const char *const words[] = {"other", "door", "bar", "other"};
    return register_kind < 4u ? words[register_kind] : "other";
}

const char *model_vendor_word(uint8_t vendor) {
    static const char *const words[] = {"other", "datecs", "daisy", "other"};
    return vendor < 4u ? words[vendor] : "other";
}

void view_export_model_put_person(model_text *out, const model_state *state, uint32_t person) {
    core_str_t name;
    if (person == 0u) {
        view_export_model_put(out, "nobody");
        return;
    }
    name = money_venue_person_name(state->venue, person);
    if (name.len > 0u) {
        model_put_str(out, name);
        return;
    }
    view_export_model_put(out, "person ");
    model_put_number(out, person);
}

static model_reply reply_of(model_text *out, bool is_error) {
    return (model_reply){.is_error = is_error, .text = {.ptr = out->text, .len = out->used}};
}

static model_reply broken(void) {
    model_text out = {.text = reply_bytes, .cap = MODEL_TEXT_BYTES};
    view_export_model_put(&out, broken_text);
    return reply_of(&out, true);
}

static model_reply echoed(const model_call *call) {
    model_text out = {.text = reply_bytes, .cap = MODEL_TEXT_BYTES};
    if (call->tail_bytes == 0u) return broken();
    model_put_str(&out, (core_str_t){(const char *)call->tail, call->tail_bytes});
    view_export_model_put(&out, "\n");
    return reply_of(&out, true);
}

static model_reply refused(int32_t month) {
    model_text out = {.text = reply_bytes, .cap = MODEL_TEXT_BYTES};
    view_export_model_put(&out, "Refused: ");
    view_export_model_put_month(&out, month);
    view_export_model_put(&out, " is not closed; close it first.\n");
    return reply_of(&out, true);
}

static model_reply exported(const model_state *state, const books_answered *answered) {
    static const model_part parts[] = {model_files, model_bank, model_fiscal, model_purchases, model_cash};
    model_text out = {.text = reply_bytes, .cap = MODEL_TEXT_BYTES};
    model_csv csv;
    if (answered->part == BOOKS_PART_MANIFEST) {
        model_manifest(&out, state, answered->month_day);
        return reply_of(&out, false);
    }
    model_csv_start(&csv, &out, state, answered->month_day);
    csv.offset = answered->offset;
    csv.paging = true;
    parts[answered->part - BOOKS_PART_FILES](&csv);
    model_csv_finish(&csv);
    return reply_of(&out, false);
}

static model_reply read_answer(const model_state *state, const books_answered *answered) {
    int32_t day = answered->month_day;
    bool part = answered->part >= BOOKS_PART_MANIFEST && answered->part <= BOOKS_PART_CASH;
    if (day < BOOKS_DAY_MIN || day > BOOKS_DAY_MAX || eutime_month_first(day) != day) return broken();
    if (answered->outcome == BOOKS_OUTCOME_REFUSED && answered->reason == BOOKS_MONTHEND_REJECT_NOT_CLOSED) return refused(day);
    if (answered->outcome != BOOKS_OUTCOME_READ || !part) return broken();
    if (!monthend_month_closed(state->months, day)) return broken();
    return exported(state, answered);
}

model_reply view_export_model_answered(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    uint8_t outcome = answered->outcome;
    if (answered->call.ticket.tool != VIEW_EXPORT_TOOL) return (model_reply){.silent = true};
    if (answered->text_bytes != call->tail_bytes) return broken();
    if (outcome == BOOKS_OUTCOME_BAD_ARGUMENTS || outcome == BOOKS_OUTCOME_BROKEN) return echoed(call);
    if (call->tail_bytes != 0u || !state->complete) return broken();
    return read_answer(state, answered);
}
