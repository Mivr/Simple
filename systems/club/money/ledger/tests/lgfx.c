#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/ledger/tests/lgfx.h"

enum { LGFX_EVENING_S = 36000 };

enum { LGFX_ORDER_BYTES = 512, LGFX_ORDER_LINES = 48 };

static char g_repeated[LGFX_NOTE_BYTES];
static char g_order[LGFX_ORDER_BYTES];
static ledger_view_t g_views[LGFX_ORDER_LINES];

void lgfx_reset(lgfx_store_t *store) {
    memset(store, 0, sizeof *store);
}

const ev_type_t *lgfx_row(uint16_t type) {
    size_t row;
    for (row = 0; row < ledger_n_types; row++) {
        if (ledger_types[row].id == type) return &ledger_types[row];
    }
    return NULL;
}

ev_t lgfx_ev(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, lgfx_row(type), payload, bytes)) memset(&event, 0xEE, sizeof event);
    event.h.corr = 77;
    event.h.mono_ms = 5000;
    return event;
}

int64_t lgfx_time(int32_t night) {
    return eutime_night_start_utc(night, CLUB_UTC_OFFSET_S) + LGFX_EVENING_S;
}

core_str_t lgfx_str(const char *text) {
    return core_str_from_cstr(text);
}

bool lgfx_str_is(core_str_t text, const char *expected) {
    size_t len = strlen(expected);
    return text.len == len && (len == 0 || (text.ptr != NULL && memcmp(text.ptr, expected, len) == 0));
}

void lgfx_set_text(char *field, size_t cap, const char *text) {
    size_t len = strlen(text);
    memset(field, 0, cap);
    memcpy(field, text, len < cap ? len : cap);
}

ledger_entry_t lgfx_typed(uint8_t direction, uint8_t kind, uint8_t category, int32_t amount_cents, int32_t night) {
    ledger_entry_t entry;
    memset(&entry, 0, sizeof entry);
    entry.night = night;
    entry.amount_cents = amount_cents;
    entry.recorded_by = LGFX_PERSON;
    entry.recorded_utc = lgfx_time(night);
    entry.direction = direction;
    entry.kind = kind;
    entry.category = category;
    lgfx_set_text(entry.counterparty, sizeof entry.counterparty, "Lemon Stall");
    return entry;
}

ledger_entry_t lgfx_entry(uint8_t direction, int32_t amount_cents, int32_t night) {
    uint8_t kind = direction == LEDGER_OUT ? LEDGER_KIND_EXPENSE : LEDGER_KIND_INCOME;
    return lgfx_typed(direction, kind, LEDGER_CATEGORY_OPERATIONS, amount_cents, night);
}

ledger_entry_t lgfx_imported(uint8_t direction, int32_t amount_cents, int32_t night, uint32_t import_key) {
    ledger_entry_t entry = lgfx_entry(direction, amount_cents, night);
    entry.recorded_by = 0;
    entry.recorded_utc = 0;
    entry.import_key = import_key;
    return entry;
}

ledger_void_t lgfx_voiding(uint32_t entry, const char *reason) {
    ledger_void_t voiding;
    memset(&voiding, 0, sizeof voiding);
    voiding.entry = entry;
    voiding.voided_by = LGFX_OTHER_PERSON;
    voiding.voided_utc = lgfx_time(LGFX_NIGHT + 1);
    voiding.reason_len = (uint8_t)strlen(reason);
    lgfx_set_text(voiding.reason, sizeof voiding.reason, reason);
    return voiding;
}

ledger_count_t lgfx_count(int32_t night, int32_t counted_cents, bool settle) {
    ledger_count_t count;
    memset(&count, 0, sizeof count);
    count.night = night;
    count.counted_cents = counted_cents;
    count.recorded_by = LGFX_PERSON;
    count.counted_utc = lgfx_time(night) + 3600;
    count.flags = settle ? LEDGER_COUNT_SETTLE : 0;
    return count;
}

ledger_count_t lgfx_imported_count(int32_t night, uint32_t import_key, int32_t counted_cents) {
    ledger_count_t count = lgfx_count(night, counted_cents, true);
    count.recorded_by = 0;
    count.counted_utc = 0;
    count.import_key = import_key;
    return count;
}

void lgfx_owner_id(uint8_t owner[TEXTPARTS_OWNER_BYTES], uint32_t number) {
    club_id_from_u32(owner, number);
}

void lgfx_owner_import(uint8_t owner[TEXTPARTS_OWNER_BYTES], int32_t night, uint32_t import_key) {
    uint32_t night_bits;
    size_t slot;
    memcpy(&night_bits, &night, sizeof night_bits);
    memset(owner, 0, TEXTPARTS_OWNER_BYTES);
    for (slot = 0; slot < 4; slot++) {
        owner[slot] = (uint8_t)(night_bits >> (8u * slot));
        owner[4 + slot] = (uint8_t)(import_key >> (8u * slot));
    }
}

textparts_part_t lgfx_part(const uint8_t owner[TEXTPARTS_OWNER_BYTES], uint8_t field, const char *text, size_t part) {
    textparts_part_t made;
    memset(&made, 0, sizeof made);
    if (!textparts_make(lgfx_str(text), part, &made)) memset(&made, 0xEE, sizeof made);
    memcpy(made.owner, owner, TEXTPARTS_OWNER_BYTES);
    made.field = field;
    return made;
}

const char *lgfx_repeat(const char *unit, size_t times) {
    size_t len = strlen(unit), slot = 0, round;
    memset(g_repeated, 0, sizeof g_repeated);
    for (round = 0; round < times && slot + len < sizeof g_repeated; round++, slot += len) {
        memcpy(&g_repeated[slot], unit, len);
    }
    return g_repeated;
}

ledger_filter_t lgfx_everything(void) {
    ledger_filter_t filter;
    memset(&filter, 0, sizeof filter);
    filter.from_night = LEDGER_NIGHT_MIN;
    filter.to_night = LEDGER_NIGHT_MAX;
    filter.with_counts = 1;
    return filter;
}

static size_t append_number(char *out, size_t slot, char letter, uint32_t number) {
    char digits[12];
    size_t used = 0;
    if (slot + 14 >= LGFX_ORDER_BYTES) return slot;
    if (slot > 0) out[slot++] = ' ';
    out[slot++] = letter;
    do {
        digits[used++] = (char)('0' + number % 10u);
        number /= 10u;
    } while (number != 0 && used < sizeof digits);
    while (used > 0) out[slot++] = digits[--used];
    return slot;
}

const char *lgfx_order(const ledger_slice_t *ledger) {
    ledger_filter_t filter = lgfx_everything();
    size_t matched = 0, written, line, slot = 0;
    memset(g_order, 0, sizeof g_order);
    written = ledger_lines(ledger, &filter, 0, g_views, LGFX_ORDER_LINES, &matched);
    for (line = 0; line < written; line++) {
        bool count = g_views[line].count != 0;
        slot = append_number(g_order, slot, count ? 'c' : 'e', count ? g_views[line].count : g_views[line].entry);
    }
    return g_order;
}
