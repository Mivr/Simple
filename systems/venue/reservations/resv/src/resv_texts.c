#include <string.h>

#include "systems/venue/reservations/resv/src/resv_part.h"

static const uint16_t text_limits[RESV_TEXT_FIELDS] = {
    RESERVATIONS_NAME_MAX, RESERVATIONS_PHONE_MAX, RESERVATIONS_EMAIL_MAX, RESERVATIONS_NOTES_MAX,
    RESERVATIONS_REASON_MAX,
};

static const uint8_t field_bits_of_texts[RESV_TEXT_FIELDS] = {
    RESERVATIONS_CHANGE_GUEST, RESERVATIONS_CHANGE_GUEST, RESERVATIONS_CHANGE_GUEST, RESERVATIONS_CHANGE_NOTES,
    RESERVATIONS_CHANGE_STATUS,
};

uint8_t resv_text_bit(uint8_t field) {
    if (field < RESERVATIONS_FIELD_NAME || field > RESERVATIONS_FIELD_REASON) return 0;
    return (uint8_t)(1u << (field - 1u));
}

uint8_t resv_field_bit_of_text(uint8_t field) {
    if (resv_text_bit(field) == 0) return 0;
    return field_bits_of_texts[field - 1u];
}

uint8_t resv_field_bits_of_texts(uint8_t texts) {
    uint8_t fields = 0;
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        if ((texts & resv_text_bit(field)) != 0) fields |= resv_field_bit_of_text(field);
    }
    return fields;
}

uint8_t resv_covered_texts(uint8_t fields) {
    uint8_t texts = 0;
    for (uint8_t field = RESERVATIONS_FIELD_NAME; field <= RESERVATIONS_FIELD_REASON; field++) {
        if ((fields & resv_field_bit_of_text(field)) != 0) texts |= resv_text_bit(field);
    }
    return texts;
}

uint16_t resv_text_max(uint8_t field) {
    if (resv_text_bit(field) == 0) return 0;
    return text_limits[field - 1u];
}

bool resv_texts_read(resv_texts *texts, const uint16_t *lengths, const unsigned char *bytes, uint32_t total) {
    uint32_t sum = 0;
    memset(texts, 0, sizeof *texts);
    for (size_t index = 0; index < RESV_TEXT_FIELDS; index++) {
        texts->lengths[index] = lengths[index];
        sum += lengths[index];
    }
    texts->bytes = bytes;
    return sum == total;
}

core_str_t resv_texts_field(const resv_texts *texts, uint8_t field) {
    size_t start = 0;
    if (resv_text_bit(field) == 0 || texts->bytes == NULL) return (core_str_t){NULL, 0};
    for (uint8_t before = RESERVATIONS_FIELD_NAME; before < field; before++) start += texts->lengths[before - 1u];
    return (core_str_t){(const char *)texts->bytes + start, texts->lengths[field - 1u]};
}
