#include "systems/club/books/booktool/src/booktool_lines.h"

static bool continues_character(char byte) {
    return ((unsigned char)byte & 0xC0u) == 0x80u;
}

static core_str_t cut(core_str_t value, size_t most, bool *was_cut) {
    *was_cut = value.len > most;
    if (!*was_cut) return value;
    value.len = most;
    while (value.len > 0 && continues_character(value.ptr[value.len])) value.len--;
    return value;
}

static bool read_text(const json_value_t *item, booktool_line_reading_t *reading, const char *field, core_str_t *out,
                      bool *was_cut, core_buf_t *text) {
    const json_value_t *given = booktool_arg(item, field);
    core_str_t value;
    *was_cut = false;
    if (given == NULL) return true;
    if (!json_get_str(given, &value) || !booktool_printable(value)) {
        booktool_put(text, booktool_field(reading, field));
        return booktool_fail(text, ": give text without control characters.");
    }
    *out = cut(value, BANKBOOK_NAME_MAX, was_cut);
    return true;
}

static bool read_party(const json_value_t *item, booktool_line_reading_t *reading, bankbook_line_t *line,
                       booktool_line_texts_t *texts, core_buf_t *text) {
    const json_value_t *given = booktool_arg(item, "party_account");
    core_str_t raw;
    size_t length = 0;
    if (given == NULL) return true;
    if (json_get_str(given, &raw) && raw.len <= BOOKTOOL_IBAN_TEXT_MAX) {
        length = booktool_compact(raw, texts->party_account, sizeof texts->party_account);
    }
    if (length == 0) {
        booktool_put(text, booktool_field(reading, "party_account"));
        return booktool_fail(text, ": give 1 to 34 letters and digits; spaces are removed.");
    }
    line->party_account_len = (uint8_t)length;
    return true;
}

bool booktool_line_texts(const json_value_t *item, booktool_line_reading_t *reading, bankbook_line_t *line,
                         booktool_line_texts_t *texts, core_buf_t *text) {
    bool name_cut = false, reference_cut = false;
    if (!read_text(item, reading, "name", &texts->name, &name_cut, text)) return false;
    if (!read_text(item, reading, "reference", &texts->reference, &reference_cut, text)) return false;
    if (!read_party(item, reading, line, texts, text)) return false;
    line->name_len = (uint8_t)texts->name.len;
    line->reference_len = (uint8_t)texts->reference.len;
    if (name_cut) line->flags |= BANKBOOK_LINE_NAME_CUT;
    if (reference_cut) line->flags |= BANKBOOK_LINE_REFERENCE_CUT;
    return true;
}
