#include "systems/club/invoices/invtool/src/invtool_internal.h"

static bool reading_field(core_str_t name, uint8_t *field) {
    return invoices_field_from_name(name, field) && *field >= 1 && *field <= INVOICES_FIELDS;
}

static bool only_with_read(const char *name, bool read_outcome, core_buf_t *text) {
    if (read_outcome) return true;
    invtool_put(text, name);
    return invtool_fail(text, ": give reading fields only with outcome read.");
}

static bool not_a_field(core_buf_t *text, const char *name, core_str_t word) {
    invtool_put(text, name);
    invtool_put(text, ": ");
    invtool_put_arg_name(text, word);
    return invtool_fail(text, " is not a reading field.");
}

static bool bad_confidence(core_buf_t *text) {
    invtool_put(text, "confidence: give an object from reading field names to whole numbers from 0 to ");
    invtool_put_u64(text, INVOICES_CONFIDENCE_MAX);
    return invtool_fail(text, ".");
}

bool invtool_confidence_arg(const json_value_t *args, bool read_outcome, invoices_reading_t *reading,
                            core_buf_t *text) {
    const json_value_t *given = invtool_arg(args, "confidence");
    size_t position;
    if (given == NULL) return true;
    if (!only_with_read("confidence", read_outcome, text)) return false;
    if (json_type(given) != JSON_OBJECT) return bad_confidence(text);
    for (position = 0; position < json_len(given); position++) {
        uint8_t field = 0;
        uint64_t sure = 0;
        core_str_t key = json_key_at(given, position);
        if (!reading_field(key, &field)) return not_a_field(text, "confidence", key);
        if (!invtool_whole(json_at(given, position), INVOICES_CONFIDENCE_MAX, &sure)) return bad_confidence(text);
        reading->confidence[field - 1u] = (uint8_t)sure;
    }
    return true;
}

bool invtool_review_arg(const json_value_t *args, bool read_outcome, invoices_reading_t *reading, core_buf_t *text) {
    const json_value_t *given = invtool_arg(args, "needs_review");
    size_t position;
    if (given == NULL) return true;
    if (!only_with_read("needs_review", read_outcome, text)) return false;
    if (json_type(given) != JSON_ARRAY) {
        return invtool_fail(text, "needs_review: give an array of reading field names.");
    }
    for (position = 0; position < json_len(given); position++) {
        core_str_t word;
        uint8_t field = 0;
        if (!json_get_str(json_at(given, position), &word)) {
            return invtool_fail(text, "needs_review: give an array of reading field names.");
        }
        if (!reading_field(word, &field)) return not_a_field(text, "needs_review", word);
        reading->review |= (uint16_t)(1u << (field - 1u));
    }
    return true;
}
