#include <string.h>

#include "systems/money/shared/money_ledger_shared/tests/ledger_scene.h"

static char scene_order[SCENE_ORDER_BYTES];
static money_ledger_shared_view scene_views[SCENE_ORDER_BYTES];
static ledger_scene_fact scene_fact;

core_str_t ledger_scene_str(const char *text) {
    return core_str_from_cstr(text);
}

bool ledger_scene_text_is(core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    return text.len == length && (length == 0 || (text.ptr != NULL && memcmp(text.ptr, expected, length) == 0));
}

ledger_scene_entry ledger_scene_typed(uint8_t direction, uint8_t kind, uint8_t category, int32_t amount_cents) {
    ledger_scene_entry given = {.direction = direction, .kind = kind, .category = category, .night = SCENE_NIGHT,
                                .amount_cents = amount_cents, .counterparty = "Lemon Stall"};
    return given;
}

ledger_scene_entry ledger_scene_given(uint8_t direction, int32_t amount_cents, int32_t night) {
    uint8_t kind = direction == LEDGER_SHARED_OUT ? LEDGER_SHARED_KIND_EXPENSE : LEDGER_SHARED_KIND_INCOME;
    ledger_scene_entry given = ledger_scene_typed(direction, kind, LEDGER_SHARED_CATEGORY_OPERATIONS, amount_cents);
    given.night = night;
    return given;
}

ledger_scene_count ledger_scene_count_given(int32_t night, int32_t counted_cents) {
    ledger_scene_count given = {.night = night, .counted_cents = counted_cents, .flags = LEDGER_SHARED_COUNT_SETTLE};
    return given;
}

ledger_scene_fact *ledger_scene_bare_fact(uint16_t kind, const void *fixed, uint32_t fixed_bytes) {
    memset(&scene_fact, 0, sizeof scene_fact);
    scene_fact.kind = kind;
    scene_fact.length = fixed_bytes;
    memcpy(scene_fact.bytes, fixed, fixed_bytes);
    return &scene_fact;
}

void ledger_scene_set_tail(ledger_scene_fact *fact, const void *tail, uint32_t tail_bytes) {
    memcpy(&fact->bytes[fact->length], tail, tail_bytes);
    fact->length += tail_bytes;
}

static uint32_t text_length(const char *text) {
    return text == NULL ? 0 : (uint32_t)strlen(text);
}

const ledger_scene_fact *ledger_scene_entry_fact(uint32_t number, const ledger_scene_entry *given) {
    uint32_t first = text_length(given->counterparty);
    uint32_t second = text_length(given->note);
    money_ledger_entry_added fixed = {.entry = number, .night = given->night, .amount_cents = given->amount_cents,
                                      .recorded_by = SCENE_PERSON, .import_key = given->import_key,
                                      .replaces = given->replaces, .direction = given->direction, .kind = given->kind,
                                      .category = given->category, .till = given->till,
                                      .counterparty_bytes = (uint16_t)first, .note_bytes = (uint16_t)second,
                                      .flags = given->flags, .text_missing = given->text_missing};
    ledger_scene_fact *fact = ledger_scene_bare_fact(MONEY_LEDGER_ENTRY_ADDED, &fixed, sizeof fixed);
    if (first > 0) ledger_scene_set_tail(fact, given->counterparty, first);
    if (second > 0) ledger_scene_set_tail(fact, given->note, second);
    return fact;
}

const ledger_scene_fact *ledger_scene_void_flagged_fact(uint32_t number, uint32_t entry, const char *reason, uint8_t flags) {
    uint32_t length = text_length(reason);
    money_ledger_entry_voided fixed = {.entry = entry, .voided_by = SCENE_OTHER_PERSON, .number = (uint16_t)number,
                                       .flags = flags, .reason_bytes = (uint8_t)length};
    ledger_scene_fact *fact = ledger_scene_bare_fact(MONEY_LEDGER_ENTRY_VOIDED, &fixed, sizeof fixed);
    if (length > 0) ledger_scene_set_tail(fact, reason, length);
    return fact;
}

const ledger_scene_fact *ledger_scene_void_fact(uint32_t number, uint32_t entry, const char *reason) {
    return ledger_scene_void_flagged_fact(number, entry, reason, 0);
}

const ledger_scene_fact *ledger_scene_count_fact(uint32_t number, const ledger_scene_count *given) {
    uint32_t length = text_length(given->note);
    money_ledger_count_recorded fixed = {.count = number, .night = given->night, .counted_cents = given->counted_cents,
                                         .recorded_by = SCENE_PERSON, .book_cents = given->book_cents,
                                         .import_key = given->import_key, .correction_entry = given->correction_entry,
                                         .note_bytes = (uint16_t)length, .flags = given->flags,
                                         .text_missing = given->text_missing};
    ledger_scene_fact *fact = ledger_scene_bare_fact(MONEY_LEDGER_COUNT_RECORDED, &fixed, sizeof fixed);
    if (length > 0) ledger_scene_set_tail(fact, given->note, length);
    return fact;
}

const ledger_scene_fact *ledger_scene_rejected_fact(void) {
    money_ledger_rejected fixed = {.subject = 1, .night = SCENE_NIGHT, .command = MONEY_LEDGER_COMMAND_ADD_ENTRY,
                                   .reason = MONEY_LEDGER_REJECT_BAD_FIELD};
    return ledger_scene_bare_fact(MONEY_LEDGER_REJECTED, &fixed, sizeof fixed);
}

void ledger_scene_reset(money_ledger_shared_ledger *ledger) {
    memset(ledger, 0, sizeof *ledger);
}

void ledger_scene_deliver(money_ledger_shared_ledger *ledger, int64_t time_us, const ledger_scene_fact *fact) {
    const ev_selector *selector = &money_ledger_shared_module.selectors[0];
    ev_head head = {.len = fact->length, .kind = fact->kind, .seq = 1, .time_us = time_us};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == fact->kind) selector->folds[index].fold(ledger, &head, fact->bytes);
    }
}

uint32_t ledger_scene_add(money_ledger_shared_ledger *ledger, const ledger_scene_entry *given) {
    uint32_t before = ledger->n_entries;
    ledger_scene_deliver(ledger, SCENE_TIME_US, ledger_scene_entry_fact(before + 1u, given));
    return ledger->n_entries > before ? ledger->n_entries : 0;
}

uint32_t ledger_scene_cash(money_ledger_shared_ledger *ledger, uint8_t direction, int32_t amount_cents, int32_t night) {
    ledger_scene_entry given = ledger_scene_given(direction, amount_cents, night);
    return ledger_scene_add(ledger, &given);
}

uint32_t ledger_scene_void_flagged(money_ledger_shared_ledger *ledger, uint32_t entry, const char *reason, uint8_t flags) {
    uint32_t before = ledger->n_voids;
    ledger_scene_deliver(ledger, SCENE_TIME_US, ledger_scene_void_flagged_fact(before + 1u, entry, reason, flags));
    return ledger->n_voids > before ? ledger->n_voids : 0;
}

uint32_t ledger_scene_void(money_ledger_shared_ledger *ledger, uint32_t entry, const char *reason) {
    return ledger_scene_void_flagged(ledger, entry, reason, 0);
}

uint32_t ledger_scene_record(money_ledger_shared_ledger *ledger, const ledger_scene_count *given) {
    uint32_t before = ledger->n_counts;
    ledger_scene_deliver(ledger, SCENE_TIME_US, ledger_scene_count_fact(before + 1u, given));
    return ledger->n_counts > before ? ledger->n_counts : 0;
}

static void book_correction(money_ledger_shared_ledger *ledger, int32_t night, int64_t difference) {
    uint8_t direction = difference < 0 ? LEDGER_SHARED_OUT : LEDGER_SHARED_IN;
    ledger_scene_entry given = ledger_scene_typed(direction, LEDGER_SHARED_KIND_CORRECTION,
                                                  LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION,
                                                  (int32_t)(difference < 0 ? -difference : difference));
    given.night = night;
    given.flags = LEDGER_SHARED_FLAG_FROM_COUNT;
    given.counterparty = NULL;
    (void)ledger_scene_add(ledger, &given);
}

uint32_t ledger_scene_record_cash(money_ledger_shared_ledger *ledger, int32_t night, int32_t counted_cents, bool settle) {
    int64_t book = money_ledger_shared_balance_before(ledger, money_ledger_shared_count_position(ledger, night));
    int64_t difference = (int64_t)counted_cents - book;
    bool corrects = settle && difference != 0;
    ledger_scene_count given = ledger_scene_count_given(night, counted_cents);
    uint32_t number;
    given.book_cents = book;
    given.correction_entry = corrects ? ledger->n_entries + 1u : 0;
    given.flags = settle ? LEDGER_SHARED_COUNT_SETTLE : 0;
    number = ledger_scene_record(ledger, &given);
    if (number != 0 && corrects) book_correction(ledger, night, difference);
    return number;
}

money_ledger_shared_filter ledger_scene_everything(void) {
    money_ledger_shared_filter filter = {.from_night = LEDGER_SHARED_NIGHT_MIN, .to_night = LEDGER_SHARED_NIGHT_MAX,
                                         .with_counts = 1};
    return filter;
}

static size_t append_number(char *out, size_t slot, char letter, uint32_t number) {
    char digits[12];
    size_t used = 0;
    if (slot + 14 >= SCENE_ORDER_BYTES) return slot;
    if (slot > 0) out[slot++] = ' ';
    out[slot++] = letter;
    do {
        digits[used++] = (char)('0' + number % 10u);
        number /= 10u;
    } while (number != 0 && used < sizeof digits);
    while (used > 0) out[slot++] = digits[--used];
    return slot;
}

const char *ledger_scene_order(const money_ledger_shared_ledger *ledger) {
    money_ledger_shared_filter filter = ledger_scene_everything();
    money_ledger_shared_page page = {.skip = 0, .cap = SCENE_ORDER_BYTES};
    size_t slot = 0;
    size_t written = money_ledger_shared_lines(ledger, &filter, &page, scene_views);
    memset(scene_order, 0, sizeof scene_order);
    for (size_t line = 0; line < written; line++) {
        bool count = scene_views[line].count != 0;
        slot = append_number(scene_order, slot, count ? 'c' : 'e', count ? scene_views[line].count : scene_views[line].entry);
    }
    return scene_order;
}
