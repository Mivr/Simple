#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "tools/convert/books/tests/books_build.h"
#include "tools/convert/books/tests/books_fuzz_gen.h"
#include "tools/convert/books/tests/books_oldlog.h"

enum { AMOUNT_LIMIT = 100000000, WHOLE_MAX = 52, TEXT_BUFFER = 256, RAW_KINDS = 25, EXTREME_BYTES = 8 };

enum { CODE_EIK_SAID = 2, CODE_EIK_SENT = 4, CODE_BIC_SAID = 8, CODE_BIC_SENT = 16, CODES_SAID = 10, CODE_BYTE = 5 };

enum { CODES_SHAPED = 32, EIK_SHORT = 9, EIK_LONG = 13, BIC_SHORT = 8, BIC_LONG = 11, DIGITS = 10, LETTERS = 26 };

fuzz_model fuzz_generated;

static char texts[24][TEXT_BUFFER];

static const uint8_t READING_FIELDS[4] = {OLD_INVOICES_FIELD_SUPPLIER, OLD_INVOICES_FIELD_NUMBER, OLD_INVOICES_FIELD_VAT_NO,
                                          OLD_INVOICES_FIELD_READER_NOTE};

char fuzz_letter(uint32_t owner, uint32_t field, uint32_t index) {
    return (char)('a' + (owner * 7u + field * 3u + index) % 26u);
}

static int64_t big(uint8_t seed) {
    static const int64_t EXTREMES[4] = {INT64_MAX, INT64_MIN, 0, -1};
    return seed % 5u < 4u ? EXTREMES[seed % 4u] : (int64_t)seed * 1000 - 100000;
}

static const char *text_of(uint32_t slot, uint32_t owner, uint32_t field, uint32_t length) {
    for (uint32_t index = 0; index < length; index++) texts[slot][index] = fuzz_letter(owner, field, index);
    texts[slot][length] = 0;
    return texts[slot];
}

static void tally(uint32_t length) {
    if (length > WHOLE_MAX) {
        fuzz_generated.cut++;
        return;
    }
    fuzz_generated.text_bytes += length;
}

static void send(const build_slot *slot, uint32_t length) {
    kit_text parts = {slot->type, slot->corr, slot->owner, slot->field, text_of(slot->field, slot->owner, slot->field, length), 1};
    if (length == 0) return;
    if (length <= WHOLE_MAX) parts.parts = 255;
    (void)convert_books_kit_log_text(&parts);
    tally(length);
}

static void count(uint32_t kind) {
    fuzz_generated.counts[kind % FUZZ_KINDS]++;
}

static void reading_amounts(old_invoices_reading_t *old, const uint8_t *chunk) {
    old->net_cents = AMOUNT_LIMIT - chunk[1] * 3;
    old->vat_cents = -AMOUNT_LIMIT + chunk[2];
    old->gross_cents = AMOUNT_LIMIT - chunk[3];
    fuzz_generated.amounts += (uint64_t)(int64_t)old->net_cents + (uint64_t)(int64_t)old->vat_cents + (uint64_t)(int64_t)old->gross_cents;
}

typedef struct code_choice {
    uint8_t field;
    uint8_t said;
    uint8_t sent;
    uint32_t max;
    uint32_t shorter;
    uint32_t longer;
} code_choice;

static const code_choice CODES[2] = {
    {OLD_INVOICES_FIELD_EIK, CODE_EIK_SAID, CODE_EIK_SENT, OLD_INVOICES_EIK_MAX, EIK_SHORT, EIK_LONG},
    {OLD_INVOICES_FIELD_BIC, CODE_BIC_SAID, CODE_BIC_SENT, OLD_INVOICES_BIC_MAX, BIC_SHORT, BIC_LONG}};

char fuzz_code_letter(uint32_t owner, uint32_t field, uint32_t index) {
    if (field == OLD_INVOICES_FIELD_EIK) return (char)('0' + (owner * 7u + index) % DIGITS);
    return (char)('A' + (owner * 7u + field * 3u + index) % LETTERS);
}

static const char *shaped_of(const code_choice *code, uint32_t owner, uint32_t length) {
    for (uint32_t index = 0; index < length; index++) texts[code->field][index] = fuzz_code_letter(owner, code->field, index);
    texts[code->field][length] = 0;
    return texts[code->field];
}

static const char *code_text(const code_choice *code, uint32_t owner, const uint8_t *chunk) {
    if ((chunk[CODE_BYTE] & CODES_SHAPED) == 0) return text_of(code->field, owner, code->field, 1u + chunk[4] % code->max);
    return shaped_of(code, owner, (chunk[4] & 1u) != 0 ? code->longer : code->shorter);
}

static uint16_t announced(uint8_t choice) {
    uint16_t codes = 0;
    for (uint32_t index = 0; index < 2u; index++) {
        if ((choice & CODES[index].said) != 0) codes = (uint16_t)(codes | (1u << (CODES[index].field - 1u)));
    }
    return codes;
}

static void send_codes(const build_slot *slot, const uint8_t *chunk) {
    for (uint32_t index = 0; index < 2u; index++) {
        const code_choice *code = &CODES[index];
        kit_text text = {slot->type, slot->corr, slot->owner, code->field, NULL, 255};
        if ((chunk[CODE_BYTE] & code->said) == 0) continue;
        if ((chunk[CODE_BYTE] & code->sent) == 0 || (chunk[CODE_BYTE] & CODES_SHAPED) == 0) fuzz_generated.must_stop = true;
        if ((chunk[CODE_BYTE] & code->sent) == 0) continue;
        text.text = code_text(code, slot->owner, chunk);
        (void)convert_books_kit_log_text(&text);
    }
}

static void reading_base(old_invoices_reading_t *old, uint32_t corr, const uint8_t *chunk) {
    memset(old, 0, sizeof *old);
    old->invoice = corr;
    old->issued_day = BUILD_DAY;
    old->currency = 978;
    old->outcome = 2;
    old->kind = 1;
    old->method = 1;
    old->codes = announced(chunk[CODE_BYTE]);
    reading_amounts(old, chunk);
}

static void reading(uint32_t corr, const uint8_t *chunk) {
    old_invoices_reading_t old;
    build_slot slot = {OLD_INVOICES_TEXT_SET, corr, corr, 0};
    uint32_t lengths[4] = {1u + chunk[1] % 90u, chunk[2] % 33u, chunk[3] % 14u, chunk[4] % 120u};
    build_file(corr, corr, NULL, NULL);
    count(1);
    reading_base(&old, corr, chunk);
    old.supplier_len = (uint8_t)lengths[0];
    old.number_len = (uint8_t)lengths[1];
    old.vat_no_len = (uint8_t)lengths[2];
    old.note_len = (uint8_t)lengths[3];
    if ((chunk[5] & 1u) != 0 && lengths[0] < WHOLE_MAX) old.supplier_len = (uint8_t)(lengths[0] + 1u);
    convert_books_kit_log(OLD_INVOICES_READING_SET, corr, &old, sizeof old);
    for (uint32_t index = 0; index < 4u; index++) {
        slot.field = READING_FIELDS[index];
        send(&slot, lengths[index]);
    }
    send_codes(&slot, chunk);
    if (old.supplier_len != lengths[0]) {
        fuzz_generated.cut++;
        fuzz_generated.text_bytes -= lengths[0];
    }
    count(0);
}

static void file(uint32_t corr, const uint8_t *chunk) {
    old_invoices_file_t old;
    build_slot slot = {OLD_INVOICES_TEXT_SET, corr, corr, OLD_INVOICES_FIELD_PATH};
    uint32_t path = 1u + chunk[1] % 120u;
    uint32_t drive = chunk[2] % 40u;
    memset(&old, 0, sizeof old);
    old.invoice = corr;
    old.size = 1u + chunk[3];
    old.seen_utc = BUILD_STAMP;
    old.modified_utc = BUILD_STAMP;
    old.mime = 1;
    old.path_len = (uint8_t)path;
    old.drive_id_len = (uint8_t)drive;
    convert_books_kit_log(OLD_INVOICES_FILE_ADDED, corr, &old, sizeof old);
    send(&slot, path);
    slot.field = OLD_INVOICES_FIELD_DRIVE_ID;
    send(&slot, drive);
    count(1);
}

static void mark(uint32_t corr, const uint8_t *chunk) {
    build_slot slot = {OLD_INVOICES_TEXT_SET, corr, corr, OLD_INVOICES_FIELD_PERSON_NOTE};
    uint32_t length = chunk[1] % 100u;
    old_invoices_mark_t old;
    memset(&old, 0, sizeof old);
    old.invoice = corr;
    old.person = BUILD_PERSON;
    old.decided_utc = BUILD_STAMP;
    old.verdict = OLD_INVOICES_VERDICT_NOT_INVOICE;
    old.note_len = (uint8_t)length;
    convert_books_kit_log(OLD_INVOICES_MARKED, corr, &old, sizeof old);
    send(&slot, length);
    count(2);
}

static void base(void) {
    if (fuzz_generated.based) return;
    fuzz_generated.based = true;
    build_base();
}

static void line(uint32_t corr, const uint8_t *chunk) {
    old_bankbook_line_t old;
    build_slot slot = {OLD_BANKBOOK_TEXT_SET, corr, 0, 1};
    uint32_t lengths[3] = {chunk[1] % 100u, chunk[2] % 60u, chunk[3] % 34u};
    base();
    memset(&old, 0, sizeof old);
    old.line = ++fuzz_generated.next_line;
    old.statement = 1;
    old.account = 1;
    old.kind = 3;
    old.rows = 1;
    old.seq = 1;
    old.amount_cents = big(chunk[4]);
    old.balance_cents = big(chunk[5]);
    old.name_len = (uint8_t)lengths[0];
    old.reference_len = (uint8_t)lengths[1];
    old.party_account_len = (uint8_t)lengths[2];
    slot.owner = old.line;
    convert_books_kit_log(OLD_BANKBOOK_LINE_SET, corr, &old, sizeof old);
    for (uint8_t field = 0; field < 3; field++) {
        slot.field = (uint8_t)(field + 1u);
        send(&slot, lengths[field]);
    }
    fuzz_generated.amounts += (uint64_t)old.amount_cents + (uint64_t)old.balance_cents;
    count(3);
}

static void member(uint32_t corr, const uint8_t *chunk) {
    old_recon_member_t old;
    build_slot slot = {OLD_RECON_TEXT_SET, corr, 0, OLD_RECON_TEXT_NOTE};
    uint32_t length = chunk[1] % 120u;
    memset(&old, 0, sizeof old);
    old.match = ++fuzz_generated.next_match;
    old.kind = 1;
    old.ref = old.match;
    old.amount_cents = (int64_t)chunk[2] * 100;
    old.night = BUILD_NIGHT;
    old.note_len = (uint8_t)length;
    old.decided_utc = BUILD_STAMP;
    slot.owner = old.match;
    convert_books_kit_log(OLD_RECON_MEMBER_ADDED, corr, &old, sizeof old);
    send(&slot, length);
    fuzz_generated.live_match = old.match;
    fuzz_generated.amounts += (uint64_t)old.amount_cents;
    count(4);
}

static void dissolve(uint32_t corr, const uint8_t *chunk) {
    old_recon_dissolve_t old;
    build_slot slot = {OLD_RECON_TEXT_SET, corr, 0, OLD_RECON_TEXT_DISSOLVE};
    uint32_t length = 1u + chunk[1] % 100u;
    if (fuzz_generated.live_match == 0) return;
    memset(&old, 0, sizeof old);
    old.match = fuzz_generated.live_match;
    old.person = BUILD_PERSON;
    old.decided_utc = BUILD_STAMP;
    old.reason_len = (uint8_t)length;
    slot.owner = old.match;
    convert_books_kit_log(OLD_RECON_DISSOLVED, corr, &old, sizeof old);
    send(&slot, length);
    fuzz_generated.live_match = 0;
    count(5);
}

static void closed(uint32_t corr, const uint8_t *chunk) {
    old_monthend_close_t old;
    int64_t figures[7];
    memset(&old, 0, sizeof old);
    old.month_day = eutime_month_first(BUILD_DAY - 31 * (1 + (int32_t)(corr % 10u)));
    old.person = BUILD_PERSON;
    old.decided_utc = BUILD_STAMP;
    fuzz_generated.closed_days[fuzz_generated.n_closed++] = old.month_day;
    for (uint32_t index = 0; index < 7u; index++) {
        figures[index] = big((uint8_t)(chunk[1] + index * chunk[2]));
        fuzz_generated.amounts += (uint64_t)figures[index];
    }
    memcpy(&old.figures, figures, sizeof figures);
    convert_books_kit_log(OLD_MONTHEND_CLOSED, corr, &old, sizeof old);
    count(6);
}

static void report(uint32_t corr, const uint8_t *chunk) {
    old_fiscal_report_t old;
    memset(&old, 0, sizeof old);
    old.device = 1;
    old.kind = 1;
    old.currency = 978;
    old.source = 1;
    old.month_day = eutime_month_first(BUILD_DAY - 31 * (1 + (int32_t)(corr % 10u)));
    fuzz_generated.report_days[fuzz_generated.n_reports++] = old.month_day;
    for (uint32_t index = 0; index < OLD_FISCAL_AMOUNTS; index++) {
        old.amounts[index] = (int64_t)chunk[(1u + index) % FUZZ_CHUNK] * 100;
        fuzz_generated.amounts += (uint64_t)old.amounts[index];
    }
    convert_books_kit_log(OLD_FISCAL_REPORT_SET, corr, &old, sizeof old);
    count(7);
}

static void rejected(uint32_t corr, const uint8_t *chunk) {
    static const uint8_t EXPECTED[4] = {8, 12, 13, 11};
    old_monthend_rejected_t old = {BUILD_DAY, (uint16_t)(0x1030 + chunk[1] % 4u), 2, 3, {0}};
    convert_books_kit_log(OLD_MONTHEND_REJECTED, corr, &old, sizeof old);
    fuzz_generated.requests += EXPECTED[chunk[1] % 4u];
    count(8);
}

static void broken(uint32_t corr, const uint8_t *chunk) {
    unsigned char payload[72];
    old_bankbook_void_t old = {7, 1, 2, 0, 5, 0, BUILD_STAMP};
    old_invoices_reading_t reading;
    build_texts none = {NULL, NULL, NULL, NULL, NULL, NULL, NULL};
    memset(payload, 0, sizeof payload);
    fuzz_generated.must_stop = true;
    if (chunk[1] % 2u == 0u) {
        memcpy(payload, &old, sizeof old);
        payload[24u + chunk[2] % 48u] = 1;
        convert_books_kit_log(OLD_BANKBOOK_VOIDED, corr, payload, sizeof payload);
        return;
    }
    reading = build_reading_of(corr, &none);
    reading.person = 1u + chunk[2];
    convert_books_kit_log(OLD_INVOICES_READING_SET, corr, &reading, sizeof reading);
}

static void raw(uint32_t corr, const uint8_t *chunk, size_t left) {
    static const uint16_t TYPES[RAW_KINDS] = {
        0x0E40, 0x0E41, 0x0E42, 0x0E43, 0x0E44, 0x0E45, 0x0E46, 0x1040, 0x1041, 0x1042, 0x1043, 0x1044, 0x1045,
        0x1050, 0x1051, 0x1052, 0x1053, 0x1060, 0x1061, 0x1062, 0x1070, 0x1071, 0x1072, 0x1073, 0x1074};
    unsigned char payload[72];
    kit_old old = {TYPES[chunk[1] % RAW_KINDS], 1, corr, payload, 72};
    memset(payload, 0, sizeof payload);
    for (size_t index = 0; index < sizeof payload && index < left; index++) payload[index] = chunk[index];
    if (chunk[2] % 4u == 0u) old.version = chunk[3];
    fuzz_generated.raw_used = true;
    convert_books_kit_log_raw(&old);
}

typedef void (*generator)(uint32_t corr, const uint8_t *chunk);

static const generator GENERATORS[10] = {reading, file, mark, line, member, dissolve, closed, report, rejected, broken};

static void one(uint32_t corr, const uint8_t *chunk, size_t left) {
    if ((chunk[0] & 0x80u) != 0) {
        raw(corr, chunk, left);
        return;
    }
    GENERATORS[chunk[0] % 10u](corr, chunk);
}

void fuzz_generate(const uint8_t *data, size_t size) {
    size_t used = 0;
    memset(&fuzz_generated, 0, sizeof fuzz_generated);
    for (uint32_t corr = 1; corr <= FUZZ_OPS && used + FUZZ_CHUNK <= size; corr++) {
        one(corr, data + used, size - used);
        used += FUZZ_CHUNK;
    }
}

static uint8_t valid_byte(const uint8_t *bytes, size_t index, uint8_t drawn) {
    if (index % FUZZ_CHUNK == 0) return (uint8_t)((drawn & 0x7Fu) % 9u);
    if (index % FUZZ_CHUNK == CODE_BYTE && bytes[index - CODE_BYTE] == 0u) return (uint8_t)(drawn | ((drawn & CODES_SAID) << 1) | CODES_SHAPED);
    return drawn;
}

void fuzz_valid_bytes(uint64_t seed, uint8_t *bytes, size_t size) {
    uint64_t state = seed * 6364136223846793005ull + 1442695040888963407ull;
    for (size_t index = 0; index < size; index++) {
        state = state * 6364136223846793005ull + 1442695040888963407ull;
        bytes[index] = valid_byte(bytes, index, (uint8_t)(state >> 33));
    }
}
