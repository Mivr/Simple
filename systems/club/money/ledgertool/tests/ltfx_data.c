#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/ledgertool/tests/ltfx.h"

enum { REPEAT_CAP = 8192, TYPES_CAP = 4096, HOUR_S = 3600, EVENING_S = 28800 };

static char g_repeated[REPEAT_CAP];
static char g_types[TYPES_CAP];

static int64_t night_start(int32_t night) {
    return eutime_night_start_utc(night, CLUB_UTC_OFFSET_S);
}

static void fill_receipt(sales_receipt_t *out, uint32_t id, int32_t night, const ltfx_receipt_t *receipt) {
    memset(out, 0, sizeof *out);
    out->receipt = id;
    out->night = night;
    out->complete_utc = night_start(night) + EVENING_S + id % HOUR_S;
    out->cash_cents = receipt->cash;
    out->card_cents = receipt->card;
    out->reg = receipt->reg;
    out->status = SALES_STATUS_COMPLETE;
    out->kind = receipt->kind;
}

bool ltfx_receipts(uint32_t first_id, uint32_t count, const char *date, const ltfx_receipt_t *receipt) {
    sales_receipt_t payload;
    uint32_t at;
    for (at = 0; at < count; at++) {
        fill_receipt(&payload, first_id + at, ltfx_night(date), receipt);
        if (!ltfx_raw(SALES_PUT_RECEIPT, &payload, sizeof payload)) return false;
    }
    return true;
}

bool ltfx_totals(const char *date, int64_t bar_cents, int64_t door_cents) {
    sales_night_totals_t totals;
    memset(&totals, 0, sizeof totals);
    totals.night = ltfx_night(date);
    totals.bar_cents = bar_cents;
    totals.door_cents = door_cents;
    return ltfx_raw(SALES_PUT_NIGHT_TOTALS, &totals, sizeof totals);
}

bool ltfx_taken(int64_t up_to_utc) {
    sales_taken_up_to_t mark;
    mark.up_to_utc = up_to_utc;
    return ltfx_raw(SALES_PUT_TAKEN_UP_TO, &mark, sizeof mark);
}

ledger_entry_t ltfx_entry(const char *date, uint8_t direction, uint8_t kind, uint8_t category, int32_t cents) {
    ledger_entry_t entry;
    memset(&entry, 0, sizeof entry);
    entry.night = ltfx_night(date);
    entry.amount_cents = cents;
    entry.recorded_by = LTFX_ANA;
    entry.recorded_utc = night_start(entry.night) + EVENING_S;
    entry.direction = direction;
    entry.kind = kind;
    entry.category = category;
    return entry;
}

static bool send_note(uint32_t owner, uint8_t field, const char *note) {
    core_str_t text = core_str_from_cstr(note);
    textparts_part_t part;
    size_t at;
    for (at = 0; at < textparts_count(text); at++) {
        if (!textparts_make(text, at, &part)) return false;
        club_id_from_u32(part.owner, owner);
        part.field = field;
        if (!ltfx_raw(LEDGER_PUT_TEXT, &part, sizeof part)) return false;
    }
    return true;
}

static uint32_t last_id(void) {
    const ev_t *fact = ltfx_log_at(ltfx_log_size() - 1u);
    uint32_t id = 0;
    if (fact != NULL) memcpy(&id, fact->p.b, sizeof id);
    return id;
}

uint32_t ltfx_add(const ledger_entry_t *entry, const char *counterparty, const char *note) {
    ledger_entry_t copy = *entry;
    uint32_t id;
    if (counterparty != NULL) memcpy(copy.counterparty, counterparty, strlen(counterparty));
    copy.note_len = note == NULL ? 0 : (uint16_t)strlen(note);
    if (!ltfx_raw(LEDGER_ADD_ENTRY, &copy, sizeof copy)) return 0;
    id = last_id();
    if (note != NULL && !send_note(id, LEDGER_TEXT_ENTRY_NOTE, note)) return 0;
    return id;
}

static uint8_t pieces_flags(const uint16_t *pieces, bool settle) {
    uint8_t flags = settle ? LEDGER_COUNT_SETTLE : 0;
    return pieces == NULL ? flags : (uint8_t)(flags | LEDGER_COUNT_HAS_PIECES);
}

uint32_t ltfx_count(const char *date, int32_t counted_cents, bool settle, const uint16_t *pieces) {
    ledger_count_t count;
    const ev_t *fact;
    uint32_t id = 0;
    size_t mark = ltfx_log_size();
    memset(&count, 0, sizeof count);
    count.night = ltfx_night(date);
    count.counted_cents = counted_cents;
    count.recorded_by = LTFX_BORIS;
    count.counted_utc = night_start(count.night) + EVENING_S + 3 * HOUR_S;
    count.flags = pieces_flags(pieces, settle);
    if (pieces != NULL) memcpy(count.pieces, pieces, sizeof count.pieces);
    if (!ltfx_raw(LEDGER_RECORD_COUNT, &count, sizeof count)) return 0;
    fact = ltfx_log_at(mark);
    if (fact != NULL) memcpy(&id, fact->p.b, sizeof id);
    return id;
}

bool ltfx_void(uint32_t entry, const char *reason) {
    ledger_void_t request;
    const ledger_record_t *record = ledger_entry(ltfx_ctx()->ledger, entry);
    memset(&request, 0, sizeof request);
    request.entry = entry;
    request.voided_by = LTFX_ANA;
    request.voided_utc = record == NULL ? 1 : record->recorded_utc + HOUR_S;
    request.reason_len = (uint8_t)strlen(reason);
    memcpy(request.reason, reason, request.reason_len);
    return ltfx_raw(LEDGER_VOID_ENTRY, &request, sizeof request);
}

const char *ltfx_repeat(const char *unit, size_t times) {
    size_t unit_len = strlen(unit), at, used = 0;
    for (at = 0; at < times && used + unit_len < sizeof g_repeated; at++) {
        memcpy(g_repeated + used, unit, unit_len);
        used += unit_len;
    }
    g_repeated[used] = 0;
    return g_repeated;
}

static const char *type_name(uint16_t type) {
    if (type == LEDGER_ENTRY_ADDED) return "entry_added";
    if (type == LEDGER_TEXT_SET) return "text_set";
    if (type == LEDGER_ENTRY_VOIDED) return "entry_voided";
    if (type == LEDGER_COUNT_RECORDED) return "count_recorded";
    if (type == LEDGER_REJECTED) return "rejected";
    return "other";
}

const char *ltfx_log_types(size_t from) {
    core_buf_t out;
    size_t at;
    if (!core_buf_init(&out, g_types, sizeof g_types)) return "";
    for (at = from; at < ltfx_log_size(); at++) {
        if (at > from) core_buf_put_char(&out, ' ');
        core_buf_put_str(&out, core_str_from_cstr(type_name(ltfx_log_type(at))));
    }
    return core_buf_cstr(&out);
}
