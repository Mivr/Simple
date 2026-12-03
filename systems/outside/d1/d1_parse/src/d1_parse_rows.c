#include <string.h>

#include "lib/fmt/jnum/jnum.h"
#include "systems/outside/d1/d1_parse/src/d1_parse_rules.h"

enum { PARTY_MAX = 255, LANG_BYTES = 2, STATUS_NAMES = 5, KIND_NAMES = 3, MS_PER_S = 1000 };

typedef bool (*decode_fn)(d1_parse_walker *walker, const jpull_tok_t *tok);

static const char *const column_names[D1_PARSE_COLS] = {
    "id",    "event", "tbl",    "party", "arrival", "status", "cancelled", "created", "updated", "lang",     "name", "phone",
    "email", "notes", "reason", "k",     "starts",  "ends",   "brand",     "series",  "extra",   "sold_out", "kind"};

static const char *const event_statuses[STATUS_NAMES] = {"draft", "published", "completed", "cancelled", "hidden"};
static const char *const event_kinds[KIND_NAMES] = {"party", "social", "education"};

static bool is_string(const jpull_tok_t *tok) { return tok->kind == JP_STRING && !tok->overlong; }

static uint8_t index_of(core_str_t text, const char *const *names, uint8_t count) {
    for (uint8_t index = 0; index < count; index++) {
        if (core_str_eq(text, core_str_from_cstr(names[index]))) return index;
    }
    return count;
}

static bool has_nul(core_str_t text) { return text.len > 0 && memchr(text.ptr, '\0', text.len) != NULL; }

static bool decode_id(d1_parse_walker *walker, const jpull_tok_t *tok) {
    if (!is_string(tok) || !d1_parse_uuid(tok->text, walker->row.ident)) return false;
    return walker->family == D1_PARSE_EVENT || !d1_parse_all_zero(walker->row.ident, D1_ID_BYTES);
}

static bool decode_event(d1_parse_walker *walker, const jpull_tok_t *tok) {
    return is_string(tok) && d1_parse_uuid(tok->text, walker->row.event) &&
           !d1_parse_all_zero(walker->row.event, D1_ID_BYTES);
}

static bool decode_tbl(d1_parse_walker *walker, const jpull_tok_t *tok) {
    if (!is_string(tok) || tok->text.len < 1 || tok->text.len > RESERVATIONS_TABLE_BYTES || has_nul(tok->text)) {
        return false;
    }
    memcpy(walker->row.table, tok->text.ptr, tok->text.len);
    return true;
}

static bool decode_party(d1_parse_walker *walker, const jpull_tok_t *tok) {
    int64_t party;
    if (tok->kind != JP_NUMBER || tok->overlong || !jnum_to_i64(tok->text, &party)) return false;
    if (party < 1 || party > PARTY_MAX) return false;
    walker->row.party = (uint8_t)party;
    return true;
}

static bool decode_arrival(d1_parse_walker *walker, const jpull_tok_t *tok) {
    return is_string(tok) && d1_parse_arrival(tok->text, &walker->row.arrival_min);
}

static bool decode_status(d1_parse_walker *walker, const jpull_tok_t *tok) {
    uint8_t found;
    if (!is_string(tok)) return false;
    if (walker->family == D1_PARSE_EVENT) {
        found = index_of(tok->text, event_statuses, STATUS_NAMES);
        walker->row.status = found;
        return found < STATUS_NAMES;
    }
    if (core_str_eq(tok->text, core_str_from_cstr("active"))) walker->row.status = RESERVATIONS_STATUS_ACTIVE;
    if (core_str_eq(tok->text, core_str_from_cstr("cancelled"))) walker->row.status = RESERVATIONS_STATUS_CANCELLED;
    return walker->row.status != 0;
}

static bool decode_time(const jpull_tok_t *tok, int64_t *millis) {
    return is_string(tok) && d1_parse_time_ms(tok->text, millis);
}

static bool decode_cancelled(d1_parse_walker *walker, const jpull_tok_t *tok) {
    if (tok->kind == JP_NULL) return true;
    walker->row.cancelled_set = decode_time(tok, &walker->row.cancelled_ms) && walker->row.cancelled_ms >= MS_PER_S;
    return walker->row.cancelled_set;
}

static bool decode_created(d1_parse_walker *walker, const jpull_tok_t *tok) {
    return decode_time(tok, &walker->row.created_ms) && walker->row.created_ms >= MS_PER_S;
}

static bool decode_updated(d1_parse_walker *walker, const jpull_tok_t *tok) {
    return decode_time(tok, &walker->row.updated_ms);
}

static bool decode_starts(d1_parse_walker *walker, const jpull_tok_t *tok) {
    return decode_time(tok, &walker->row.starts_ms);
}

static bool decode_ends(d1_parse_walker *walker, const jpull_tok_t *tok) { return decode_time(tok, &walker->row.ends_ms); }

static bool decode_key(d1_parse_walker *walker, const jpull_tok_t *tok) {
    return is_string(tok) && d1_parse_key_ms(tok->text, &walker->row.key_ms);
}

static bool decode_lang(d1_parse_walker *walker, const jpull_tok_t *tok) {
    const char *text = tok->text.ptr;
    if (tok->overlong) return false;
    if (tok->kind == JP_STRING && tok->text.len == LANG_BYTES && text[0] >= 'a' && text[0] <= 'z' && text[1] >= 'a' &&
        text[1] <= 'z') {
        memcpy(walker->row.lang, text, LANG_BYTES);
    }
    return true;
}

static bool decode_name(d1_parse_walker *walker, const jpull_tok_t *tok) {
    if (walker->family == D1_PARSE_RESV) return d1_parse_text_decode(walker, tok, 0);
    return d1_parse_name_decode(walker, tok);
}

static bool decode_phone(d1_parse_walker *walker, const jpull_tok_t *tok) { return d1_parse_text_decode(walker, tok, 1); }

static bool decode_email(d1_parse_walker *walker, const jpull_tok_t *tok) { return d1_parse_text_decode(walker, tok, 2); }

static bool decode_notes(d1_parse_walker *walker, const jpull_tok_t *tok) { return d1_parse_text_decode(walker, tok, 3); }

static bool decode_reason(d1_parse_walker *walker, const jpull_tok_t *tok) {
    return d1_parse_text_decode(walker, tok, 4);
}

static bool decode_brand(d1_parse_walker *walker, const jpull_tok_t *tok) {
    uint8_t ident[D1_ID_BYTES];
    return is_string(tok) && d1_parse_uuid(tok->text, ident) &&
           d1_parse_brand_slot(walker->slice.brands, ident, &walker->row.brand);
}

static bool decode_series(d1_parse_walker *walker, const jpull_tok_t *tok) {
    if (tok->kind == JP_NULL || (is_string(tok) && tok->text.len == 0)) return true;
    return is_string(tok) && d1_parse_uuid(tok->text, walker->row.series);
}

static void extra_piece(d1_parse_walker *walker, core_str_t piece) {
    uint8_t ident[D1_ID_BYTES], slot;
    if (d1_parse_uuid(piece, ident) && d1_parse_brand_slot(walker->slice.brands, ident, &slot)) {
        walker->row.extra = (uint8_t)(walker->row.extra | 1u << (slot - 1u));
    }
}

static bool decode_extra(d1_parse_walker *walker, const jpull_tok_t *tok) {
    core_str_t rest, piece;
    if (tok->kind == JP_NULL) return true;
    if (!is_string(tok)) return false;
    rest = tok->text;
    for (bool more = true; more;) {
        more = core_str_split_once(rest, core_str_from_cstr(","), &piece, &rest);
        extra_piece(walker, piece);
    }
    return true;
}

static bool decode_sold_out(d1_parse_walker *walker, const jpull_tok_t *tok) {
    int64_t number;
    if (tok->overlong) return false;
    if (tok->kind == JP_TRUE) walker->row.flags = 1;
    if (tok->kind == JP_NUMBER && jnum_to_i64(tok->text, &number) && number == 1) walker->row.flags = 1;
    return true;
}

static bool decode_kind(d1_parse_walker *walker, const jpull_tok_t *tok) {
    uint8_t found;
    if (tok->overlong) return false;
    found = tok->kind == JP_STRING ? index_of(tok->text, event_kinds, KIND_NAMES) : KIND_NAMES;
    walker->row.kind = found < KIND_NAMES ? (uint8_t)(found + 1) : 0;
    return true;
}

static const decode_fn decoders[D1_PARSE_COLS] = {
    decode_id,        decode_event,   decode_tbl,     decode_party, decode_arrival, decode_status,
    decode_cancelled, decode_created, decode_updated, decode_lang,  decode_name,    decode_phone,
    decode_email,     decode_notes,   decode_reason,  decode_key,   decode_starts,  decode_ends,
    decode_brand,     decode_series,  decode_extra,   decode_sold_out, decode_kind};

void d1_parse_row_key(d1_parse_walker *walker, core_str_t name) {
    uint8_t column = name.ptr == NULL ? D1_PARSE_COL_NONE : index_of(name, column_names, D1_PARSE_COLS);
    uint32_t mark;
    walker->envelope.member = D1_PARSE_COL_NONE;
    if (column == D1_PARSE_COL_NONE || (walker->columns & 1u << column) == 0) return;
    mark = 1u << column;
    if ((walker->row.seen & mark) != 0) walker->row.bad |= mark;
    walker->row.seen |= mark;
    walker->envelope.member = column;
}

void d1_parse_row_value(d1_parse_walker *walker, const jpull_tok_t *tok) {
    uint8_t column = walker->envelope.member;
    uint32_t mark;
    walker->envelope.member = D1_PARSE_COL_NONE;
    if (column >= D1_PARSE_COLS) return;
    mark = 1u << column;
    if ((walker->row.bad & mark) == 0 && tok->kind != JP_BEGIN_OBJ && tok->kind != JP_BEGIN_ARR &&
        decoders[column](walker, tok)) {
        walker->row.good |= mark;
    } else {
        walker->row.bad |= mark;
    }
}

bool d1_parse_column_ok(const d1_parse_walker *walker, uint8_t column) {
    uint32_t mark = 1u << column;
    return (walker->row.good & mark) != 0 && (walker->row.bad & mark) == 0;
}
