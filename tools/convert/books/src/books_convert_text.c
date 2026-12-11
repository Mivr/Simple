#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/books/src/books_convert_internal.h"

static const books_convert_text FILE_TEXTS[] = {
    {OLD_INVOICES_FIELD_PATH, offsetof(old_invoices_file_t, path_len), OLD_INVOICES_PATH_MAX, INVOICES_MISSING_PATH},
    {OLD_INVOICES_FIELD_DRIVE_ID, offsetof(old_invoices_file_t, drive_id_len), OLD_INVOICES_DRIVE_ID_MAX,
     INVOICES_MISSING_DRIVE_ID},
};

static const books_convert_text READING_TEXTS[] = {
    {OLD_INVOICES_FIELD_SUPPLIER, offsetof(old_invoices_reading_t, supplier_len), OLD_INVOICES_SUPPLIER_MAX,
     INVOICES_MISSING_SUPPLIER},
    {OLD_INVOICES_FIELD_NUMBER, offsetof(old_invoices_reading_t, number_len), OLD_INVOICES_NUMBER_MAX, INVOICES_MISSING_NUMBER},
    {OLD_INVOICES_FIELD_VAT_NO, offsetof(old_invoices_reading_t, vat_no_len), OLD_INVOICES_VAT_NO_MAX, INVOICES_MISSING_VAT_NO},
    {OLD_INVOICES_FIELD_READER_NOTE, offsetof(old_invoices_reading_t, note_len), OLD_INVOICES_NOTE_MAX, INVOICES_MISSING_NOTE},
    {OLD_INVOICES_FIELD_EIK, BOOKS_CONVERT_CODE, OLD_INVOICES_EIK_MAX, 0},
    {OLD_INVOICES_FIELD_BIC, BOOKS_CONVERT_CODE, OLD_INVOICES_BIC_MAX, 0},
    {OLD_INVOICES_FIELD_IBAN, BOOKS_CONVERT_CODE, OLD_INVOICES_IBAN_MAX, INVOICES_MISSING_IBAN},
};

static const books_convert_text MARKED_TEXTS[] = {
    {OLD_INVOICES_FIELD_PERSON_NOTE, offsetof(old_invoices_mark_t, note_len), OLD_INVOICES_NOTE_MAX, 1},
};

static const books_convert_text PAYMENT_TEXTS[] = {
    {OLD_INVOICES_FIELD_PERSON_NOTE, offsetof(old_invoices_payment_t, note_len), OLD_INVOICES_NOTE_MAX, 1},
};

static const books_convert_text LINE_TEXTS[] = {
    {OLD_BANKBOOK_TEXT_NAME, offsetof(old_bankbook_line_t, name_len), OLD_BANKBOOK_NAME_MAX, BOOKS_MISSING_NAME},
    {OLD_BANKBOOK_TEXT_REFERENCE, offsetof(old_bankbook_line_t, reference_len), OLD_BANKBOOK_REFERENCE_MAX,
     BOOKS_MISSING_REFERENCE},
    {OLD_BANKBOOK_TEXT_PARTY_ACCOUNT, offsetof(old_bankbook_line_t, party_account_len), OLD_BANKBOOK_PARTY_ACCOUNT_MAX,
     BOOKS_MISSING_PARTY_ACCOUNT},
};

static const books_convert_text MEMBER_TEXTS[] = {
    {OLD_RECON_TEXT_NOTE, offsetof(old_recon_member_t, note_len), OLD_RECON_NOTE_MAX, 1},
};

static const books_convert_text DISSOLVE_TEXTS[] = {
    {OLD_RECON_TEXT_DISSOLVE, offsetof(old_recon_dissolve_t, reason_len), OLD_RECON_NOTE_MAX, 1},
};

typedef struct text_table {
    const books_convert_text *rows;
    uint32_t count;
} text_table;

static const text_table TABLES[] = {
    {NULL, 0},
    {FILE_TEXTS, sizeof FILE_TEXTS / sizeof FILE_TEXTS[0]},
    {READING_TEXTS, sizeof READING_TEXTS / sizeof READING_TEXTS[0]},
    {READING_TEXTS, sizeof READING_TEXTS / sizeof READING_TEXTS[0]},
    {MARKED_TEXTS, 1},
    {PAYMENT_TEXTS, 1},
    {LINE_TEXTS, sizeof LINE_TEXTS / sizeof LINE_TEXTS[0]},
    {MEMBER_TEXTS, 1},
    {DISSOLVE_TEXTS, 1},
    {NULL, 0},
};

_Static_assert(sizeof TABLES / sizeof TABLES[0] == BOOKS_CONVERT_HELD_LONE + 1, "one table per held kind");

const books_convert_text *books_convert_texts_of(books_convert_held held, uint32_t *count) {
    *count = TABLES[held].count;
    return TABLES[held].rows;
}

uint16_t books_convert_codes_of(const unsigned char *old, books_convert_held held) {
    uint16_t codes = 0;
    if (held == BOOKS_CONVERT_HELD_READING || held == BOOKS_CONVERT_HELD_CORRECTED) {
        memcpy(&codes, old + BOOKS_CONVERT_CODES_AT, sizeof codes);
    }
    return codes;
}

uint16_t books_convert_declared(const books_convert_text *text, const unsigned char *old, uint16_t codes) {
    if (text->length_at != BOOKS_CONVERT_CODE) return old[text->length_at];
    return (codes >> (text->field - 1u)) & 1u ? text->capacity : 0;
}

void books_convert_open_stages(books_convert *books, const unsigned char *old, books_convert_held held, uint16_t codes) {
    uint32_t count = 0;
    const books_convert_text *rows = books_convert_texts_of(held, &count);
    uint32_t owner = 0;
    memcpy(&owner, old, sizeof owner);
    for (uint32_t index = 0; index < count; index++) {
        uint16_t declared = books_convert_declared(&rows[index], old, codes);
        if (declared == 0) {
            memset(&books->stage[index], 0, sizeof books->stage[index]);
            continue;
        }
        books_convert_stage_open(&books->stage[index], owner, rows[index].field, declared);
    }
}

static bool code_arrived(const books_convert_stage *stage, const books_convert_text *row) {
    return stage->state.n_parts == 1u && books_convert_code_ok(row->field, stage->text, stage->state.len);
}

static bool whole(const books_convert_stage *stage, const books_convert_text *row, uint32_t owner, uint16_t declared) {
    if (declared == 0 || !books_convert_stage_owns(stage, owner, row->field) || !books_convert_stage_complete(stage)) return false;
    if (row->length_at == BOOKS_CONVERT_CODE) return code_arrived(stage, row);
    return stage->state.len == declared;
}

static const char EIK_PENDING[] = "eik_never_arrived";
static const char BIC_PENDING[] = "bic_never_arrived";

static const char *pending_name(const books_convert_text *row) {
    if (row->field == OLD_INVOICES_FIELD_EIK) return EIK_PENDING;
    return row->field == OLD_INVOICES_FIELD_BIC ? BIC_PENDING : NULL;
}

void books_convert_gather(const books_convert *books, books_convert_held held, const unsigned char *old, books_convert_texts *texts) {
    uint32_t count = 0;
    const books_convert_text *rows = books_convert_texts_of(held, &count);
    uint16_t codes = books_convert_codes_of(old, held);
    uint32_t owner = 0;
    memcpy(&owner, old, sizeof owner);
    memset(texts, 0, sizeof *texts);
    for (uint32_t index = 0; index < count; index++) {
        uint16_t declared = books_convert_declared(&rows[index], old, codes);
        bool intact = whole(&books->stage[index], &rows[index], owner, declared);
        texts->length[index] = intact ? books->stage[index].state.len : 0;
        if (declared != 0 && !intact) texts->missing = (uint8_t)(texts->missing | rows[index].missing);
        if (declared != 0 && !intact && rows[index].length_at == BOOKS_CONVERT_CODE && texts->pending == NULL) {
            texts->pending = pending_name(&rows[index]);
        }
        if (rows[index].length_at != BOOKS_CONVERT_CODE) texts->total += texts->length[index];
    }
}

uint32_t books_convert_append(const books_convert *books, unsigned char *cursor, const books_convert_texts *texts, uint32_t tail_rows) {
    uint32_t used = 0;
    for (uint32_t index = 0; index < tail_rows; index++) {
        if (texts->length[index] == 0) continue;
        memcpy(cursor + used, books->stage[index].text, texts->length[index]);
        used += texts->length[index];
    }
    return used;
}
