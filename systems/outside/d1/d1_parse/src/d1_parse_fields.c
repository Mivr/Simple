#include <string.h>

#include "systems/outside/d1/d1_parse/src/d1_parse_rules.h"

static const uint16_t text_max[D1_PARSE_TEXT_FIELDS] = {RESERVATIONS_NAME_MAX, RESERVATIONS_PHONE_MAX,
                                                        RESERVATIONS_EMAIL_MAX, RESERVATIONS_NOTES_MAX,
                                                        RESERVATIONS_REASON_MAX};
static const uint16_t text_room_at[D1_PARSE_TEXT_FIELDS] = {
    0, RESERVATIONS_NAME_MAX, RESERVATIONS_NAME_MAX + RESERVATIONS_PHONE_MAX,
    RESERVATIONS_NAME_MAX + RESERVATIONS_PHONE_MAX + RESERVATIONS_EMAIL_MAX,
    RESERVATIONS_NAME_MAX + RESERVATIONS_PHONE_MAX + RESERVATIONS_EMAIL_MAX + RESERVATIONS_NOTES_MAX};

_Static_assert(RESERVATIONS_NAME_MAX + RESERVATIONS_PHONE_MAX + RESERVATIONS_EMAIL_MAX + RESERVATIONS_NOTES_MAX +
                       RESERVATIONS_REASON_MAX ==
                   D1_PARSE_TEXT_ROOM,
               "the text room holds every reservation text at its most");

char *d1_parse_row_text_room(d1_parse_row *row, size_t field) { return row->text + text_room_at[field]; }

core_str_t d1_parse_row_text(const d1_parse_row *row, size_t field) {
    return (core_str_t){row->text + text_room_at[field], row->text_len[field]};
}

static bool text_or_null(const jpull_tok_t *tok, core_str_t *text) {
    *text = (core_str_t){NULL, 0};
    if (tok->kind == JP_NULL) return true;
    if (tok->kind != JP_STRING || tok->overlong) return false;
    if (tok->text.len > 0 && memchr(tok->text.ptr, '\0', tok->text.len) != NULL) return false;
    *text = tok->text;
    return true;
}

bool d1_parse_text_decode(d1_parse_walker *walker, const jpull_tok_t *tok, size_t field) {
    core_str_t text, cut;
    if (!text_or_null(tok, &text)) return false;
    cut = d1_parse_cut(text, text_max[field]);
    if (cut.len > 0) memcpy(d1_parse_row_text_room(&walker->row, field), cut.ptr, cut.len);
    walker->row.text_len[field] = (uint16_t)cut.len;
    return true;
}

bool d1_parse_name_decode(d1_parse_walker *walker, const jpull_tok_t *tok) {
    core_str_t text, trimmed, cut;
    if (!text_or_null(tok, &text)) return false;
    trimmed = core_str_trim(text);
    cut = d1_parse_cut(trimmed, D1_PARSE_NAME_MAX);
    if (cut.len > 0) memcpy(walker->row.name, cut.ptr, cut.len);
    walker->row.name_len = (uint8_t)cut.len;
    walker->row.slug_len = (uint8_t)d1_parse_slug_body(trimmed, walker->row.slug_body, &walker->row.slug_fits);
    return true;
}

static bool brand_usable(const d1_parse_brand *brand) {
    return brand->brand >= 1 && brand->brand <= D1_PARSE_BRANDS_MAX && brand->name_bytes <= D1_PARSE_BRAND_NAME_MAX &&
           brand->url_bytes <= D1_PARSE_BRAND_URL_MAX;
}

bool d1_parse_brand_slot(const d1_parse_brands *brands, const uint8_t ident[D1_ID_BYTES], uint8_t *slot) {
    size_t count;
    if (brands == NULL) return false;
    count = brands->count < D1_PARSE_BRANDS_MAX ? brands->count : D1_PARSE_BRANDS_MAX;
    for (size_t index = 0; index < count; index++) {
        const d1_parse_brand *brand = &brands->brand[index];
        if (brand_usable(brand) && memcmp(brand->outside, ident, D1_ID_BYTES) == 0) {
            *slot = brand->brand;
            return true;
        }
    }
    return false;
}

static bool put_brand(d1_parse_walker *walker, const d1_parse_brand *brand) {
    calendar_put_brand put;
    char tail[D1_PARSE_BRAND_NAME_MAX + D1_PARSE_BRAND_URL_MAX];
    memset(&put, 0, sizeof put);
    put.brand = brand->brand;
    put.name_bytes = brand->name_bytes;
    put.url_bytes = brand->url_bytes;
    memcpy(tail, brand->name, brand->name_bytes);
    memcpy(tail + brand->name_bytes, brand->url, brand->url_bytes);
    return d1_parse_issue(walker, D1_PARSE_PUT_BRAND, &put, (core_str_t){tail, (size_t)put.name_bytes + put.url_bytes});
}

bool d1_parse_put_brands(d1_parse_walker *walker) {
    const d1_parse_brands *brands = walker->slice.brands;
    size_t count = brands->count < D1_PARSE_BRANDS_MAX ? brands->count : D1_PARSE_BRANDS_MAX;
    d1_arg_page page;
    memcpy(&page, walker->arg, sizeof page);
    if (walker->operation != D1_OP_EVENTS || page.page != 0) return true;
    for (size_t index = 0; index < count; index++) {
        if (brand_usable(&brands->brand[index]) && !put_brand(walker, &brands->brand[index])) return false;
    }
    return true;
}
