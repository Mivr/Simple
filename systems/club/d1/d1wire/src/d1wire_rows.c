#include <string.h>

#include "lib/fmt/jnum/jnum.h"
#include "systems/club/d1/d1wire/src/d1wire_internal.h"

enum { PARTY_MAX = 255, LANG_BYTES = 2, STATUS_NAMES = 5, KIND_NAMES = 3, MS_PER_S = 1000 };

typedef bool (*decode_fn)(d1_walk_t *walk, const jpull_tok_t *tok);

static const char *const column_names[D1_COLS] = {
    "id",    "event", "tbl",   "party", "arrival", "status", "cancelled", "created", "updated", "lang",   "name",    "phone",
    "email", "notes", "reason", "k",    "starts",  "ends",   "brand",     "series",  "extra",   "sold_out", "kind"};

static const char *const event_statuses[STATUS_NAMES] = {"draft", "published", "completed", "cancelled", "hidden"};
static const char *const event_kinds[KIND_NAMES] = {"party", "social", "education"};
static const size_t text_room_at[RESV_TEXT_FIELDS] = {0, RESV_NAME_MAX, RESV_NAME_MAX + RESV_PHONE_MAX,
                                                      RESV_NAME_MAX + RESV_PHONE_MAX + RESV_EMAIL_MAX,
                                                      RESV_NAME_MAX + RESV_PHONE_MAX + RESV_EMAIL_MAX + RESV_NOTES_MAX};
static const uint16_t text_max[RESV_TEXT_FIELDS] = {RESV_NAME_MAX, RESV_PHONE_MAX, RESV_EMAIL_MAX, RESV_NOTES_MAX,
                                                    RESV_CANCEL_REASON_MAX};

static bool is_string(const jpull_tok_t *tok) { return tok->kind == JP_STRING && !tok->overlong; }

static bool has_nul(core_str_t text) { return text.len > 0 && memchr(text.ptr, '\0', text.len) != NULL; }

static bool text_or_null(const jpull_tok_t *tok, core_str_t *text) {
    *text = (core_str_t){NULL, 0};
    if (tok->kind == JP_NULL) return true;
    if (!is_string(tok) || has_nul(tok->text)) return false;
    *text = tok->text;
    return true;
}

static uint8_t index_of(core_str_t text, const char *const *names, uint8_t count) {
    for (uint8_t pos = 0; pos < count; pos++) {
        if (core_str_eq(text, core_str_from_cstr(names[pos]))) return pos;
    }
    return count;
}

static bool decode_id(d1_walk_t *walk, const jpull_tok_t *tok) {
    if (!is_string(tok) || !d1_uuid_lower(tok->text, walk->row.ident)) return false;
    return walk->family == D1_FAMILY_EVENT || !d1_all_zero(walk->row.ident, D1_ID_BYTES);
}

static bool decode_event(d1_walk_t *walk, const jpull_tok_t *tok) {
    return is_string(tok) && d1_uuid_lower(tok->text, walk->row.event) && !d1_all_zero(walk->row.event, D1_ID_BYTES);
}

static bool decode_tbl(d1_walk_t *walk, const jpull_tok_t *tok) {
    if (!is_string(tok) || tok->text.len < 1 || tok->text.len > RESV_TABLE_BYTES || has_nul(tok->text)) return false;
    memcpy(walk->row.table, tok->text.ptr, tok->text.len);
    return true;
}

static bool decode_party(d1_walk_t *walk, const jpull_tok_t *tok) {
    int64_t party;
    if (tok->kind != JP_NUMBER || tok->overlong || !jnum_to_i64(tok->text, &party)) return false;
    if (party < 1 || party > PARTY_MAX) return false;
    walk->row.party = (uint8_t)party;
    return true;
}

static bool decode_arrival(d1_walk_t *walk, const jpull_tok_t *tok) {
    return is_string(tok) && d1wire_arrival(tok->text, &walk->row.arrival_min);
}

static bool decode_status(d1_walk_t *walk, const jpull_tok_t *tok) {
    uint8_t found;
    if (!is_string(tok)) return false;
    if (walk->family == D1_FAMILY_EVENT) {
        found = index_of(tok->text, event_statuses, STATUS_NAMES);
        walk->row.status = found;
        return found < STATUS_NAMES;
    }
    if (core_str_eq(tok->text, core_str_from_cstr("active"))) walk->row.status = RESV_ACTIVE;
    if (core_str_eq(tok->text, core_str_from_cstr("cancelled"))) walk->row.status = RESV_CANCELLED;
    return walk->row.status != 0;
}

static bool decode_time(const jpull_tok_t *tok, int64_t *millis) { return is_string(tok) && d1wire_time_ms(tok->text, millis); }

static bool decode_cancelled(d1_walk_t *walk, const jpull_tok_t *tok) {
    if (tok->kind == JP_NULL) return true;
    walk->row.cancelled_set = decode_time(tok, &walk->row.cancelled_ms) && walk->row.cancelled_ms >= MS_PER_S;
    return walk->row.cancelled_set;
}

static bool decode_created(d1_walk_t *walk, const jpull_tok_t *tok) {
    return decode_time(tok, &walk->row.created_ms) && walk->row.created_ms >= MS_PER_S;
}

static bool decode_updated(d1_walk_t *walk, const jpull_tok_t *tok) { return decode_time(tok, &walk->row.updated_ms); }

static bool decode_starts(d1_walk_t *walk, const jpull_tok_t *tok) { return decode_time(tok, &walk->row.starts_ms); }

static bool decode_ends(d1_walk_t *walk, const jpull_tok_t *tok) { return decode_time(tok, &walk->row.ends_ms); }

static bool decode_k(d1_walk_t *walk, const jpull_tok_t *tok) {
    return is_string(tok) && d1wire_key_ms(tok->text, &walk->row.k_ms);
}

static bool decode_lang(d1_walk_t *walk, const jpull_tok_t *tok) {
    const char *pos = tok->text.ptr;
    if (tok->overlong) return false;
    if (tok->kind == JP_STRING && tok->text.len == LANG_BYTES && pos[0] >= 'a' && pos[0] <= 'z' && pos[1] >= 'a' &&
        pos[1] <= 'z') {
        memcpy(walk->row.lang, pos, LANG_BYTES);
    }
    return true;
}

static bool decode_resv_text(d1_walk_t *walk, const jpull_tok_t *tok, size_t field) {
    core_str_t text, cut;
    if (!text_or_null(tok, &text)) return false;
    cut = d1_cut(text, text_max[field]);
    if (cut.len > 0 && textparts_count(cut) == 0) return false;
    if (cut.len > 0) memcpy(d1_row_text_room(&walk->row, field), cut.ptr, cut.len);
    walk->row.text_len[field] = (uint16_t)cut.len;
    return true;
}

static bool decode_calendar_name(d1_walk_t *walk, const jpull_tok_t *tok) {
    core_str_t text, trimmed, cut;
    size_t slug_len;
    if (!text_or_null(tok, &text)) return false;
    trimmed = core_str_trim(text);
    cut = d1_cut(trimmed, CAL_TEXT);
    memcpy(walk->row.name, cut.ptr == NULL ? "" : cut.ptr, cut.len);
    walk->row.name_len = (uint8_t)cut.len;
    slug_len = d1_slug_body(trimmed, walk->row.slug_body, &walk->row.slug_fits);
    walk->row.slug_len = (uint8_t)slug_len;
    return true;
}

static bool decode_name(d1_walk_t *walk, const jpull_tok_t *tok) {
    if (walk->family == D1_FAMILY_RESV) return decode_resv_text(walk, tok, RESV_TEXT_NAME - 1);
    return decode_calendar_name(walk, tok);
}

static bool decode_phone(d1_walk_t *walk, const jpull_tok_t *tok) {
    return decode_resv_text(walk, tok, RESV_TEXT_PHONE - 1);
}

static bool decode_email(d1_walk_t *walk, const jpull_tok_t *tok) {
    return decode_resv_text(walk, tok, RESV_TEXT_EMAIL - 1);
}

static bool decode_notes(d1_walk_t *walk, const jpull_tok_t *tok) {
    return decode_resv_text(walk, tok, RESV_TEXT_NOTES - 1);
}

static bool decode_reason(d1_walk_t *walk, const jpull_tok_t *tok) {
    return decode_resv_text(walk, tok, RESV_TEXT_REASON - 1);
}

static bool decode_brand(d1_walk_t *walk, const jpull_tok_t *tok) {
    uint8_t ident[D1_ID_BYTES];
    return is_string(tok) && d1_uuid_lower(tok->text, ident) && d1_brand_slot(walk->session, ident, &walk->row.brand);
}

static bool decode_series(d1_walk_t *walk, const jpull_tok_t *tok) {
    if (tok->kind == JP_NULL || (is_string(tok) && tok->text.len == 0)) return true;
    return is_string(tok) && d1_uuid_lower(tok->text, walk->row.series);
}

static void extra_piece(d1_walk_t *walk, core_str_t piece) {
    uint8_t ident[D1_ID_BYTES], slot;
    if (d1_uuid_lower(piece, ident) && d1_brand_slot(walk->session, ident, &slot)) {
        walk->row.extra = (uint8_t)(walk->row.extra | 1u << (slot - 1));
    }
}

static bool decode_extra(d1_walk_t *walk, const jpull_tok_t *tok) {
    core_str_t rest, piece;
    if (tok->kind == JP_NULL) return true;
    if (!is_string(tok)) return false;
    rest = tok->text;
    for (bool more = true; more;) {
        more = core_str_split_once(rest, core_str_from_cstr(","), &piece, &rest);
        extra_piece(walk, piece);
    }
    return true;
}

static bool decode_sold_out(d1_walk_t *walk, const jpull_tok_t *tok) {
    int64_t number;
    if (tok->overlong) return false;
    if (tok->kind == JP_TRUE) walk->row.flags = 1;
    if (tok->kind == JP_NUMBER && jnum_to_i64(tok->text, &number) && number == 1) walk->row.flags = 1;
    return true;
}

static bool decode_kind(d1_walk_t *walk, const jpull_tok_t *tok) {
    uint8_t found;
    if (tok->overlong) return false;
    found = tok->kind == JP_STRING ? index_of(tok->text, event_kinds, KIND_NAMES) : KIND_NAMES;
    walk->row.kind = found < KIND_NAMES ? (uint8_t)(found + 1) : 0;
    return true;
}

static const decode_fn decoders[D1_COLS] = {
    decode_id,      decode_event,   decode_tbl,    decode_party,  decode_arrival,  decode_status,
    decode_cancelled, decode_created, decode_updated, decode_lang, decode_name,     decode_phone,
    decode_email,   decode_notes,   decode_reason, decode_k,      decode_starts,   decode_ends,
    decode_brand,   decode_series,  decode_extra,  decode_sold_out, decode_kind};

char *d1_row_text_room(d1_row_t *row, size_t field) { return row->text + text_room_at[field]; }

core_str_t d1_row_text(const d1_row_t *row, size_t field) {
    return (core_str_t){row->text + text_room_at[field], row->text_len[field]};
}

void d1_row_begin(d1_walk_t *walk) {
    memset(&walk->row, 0, sizeof walk->row);
    walk->member = D1_COL_NONE;
}

void d1_row_key(d1_walk_t *walk, core_str_t name) {
    uint8_t column = name.ptr == NULL ? D1_COL_NONE : index_of(name, column_names, D1_COLS);
    uint32_t bit;
    walk->member = D1_COL_NONE;
    if (column == D1_COL_NONE || (walk->columns & 1u << column) == 0) return;
    bit = 1u << column;
    if ((walk->row.seen & bit) != 0) walk->row.bad |= bit;
    walk->row.seen |= bit;
    walk->member = column;
}

void d1_row_value(d1_walk_t *walk, const jpull_tok_t *tok) {
    uint8_t column = walk->member;
    uint32_t bit;
    walk->member = D1_COL_NONE;
    if (column == D1_COL_NONE) return;
    bit = 1u << column;
    if ((walk->row.bad & bit) == 0 && tok->kind != JP_BEGIN_OBJ && tok->kind != JP_BEGIN_ARR &&
        decoders[column](walk, tok)) {
        walk->row.good |= bit;
    } else {
        walk->row.bad |= bit;
    }
}

bool d1_column_ok(const d1_walk_t *walk, uint8_t column) {
    uint32_t bit = 1u << column;
    return (walk->row.good & bit) != 0 && (walk->row.bad & bit) == 0;
}
