#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/shared/money_invoices/tests/money_invoices_bench.h"
#include "systems/money/shared/money_invoices/tests/money_invoices_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 8, OP_BYTES = 8, OP_MAX = 64, KIT_ONE_IN = 16, PRESETS = 10, PAYLOAD_BYTES = 1024 };

typedef struct source {
    uint64_t state;
    uint32_t next;
    bool kit;
} source;

static money_invoices_slice actual_direct;
static money_invoices_slice presets[PRESETS];
static bool preset_ready[PRESETS];
static unsigned char payload[PAYLOAD_BYTES];

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t draw(source *random, uint32_t bound) {
    random->state ^= random->state << 13;
    random->state ^= random->state >> 7;
    random->state ^= random->state << 17;
    return (uint32_t)((random->state >> 11) % bound);
}

static uint32_t pick_invoice(source *random) {
    static const uint32_t edges[] = {0, MONEY_INVOICES_CAP, MONEY_INVOICES_CAP + 1u, UINT32_MAX, 9};
    uint32_t mode = draw(random, 10);
    if (mode < 6) return 1 + draw(random, 4);
    if (mode == 6) return random->next;
    return edges[draw(random, 5)];
}

static int32_t pick_day(source *random) {
    static const int32_t days[] = {0, 10957, 47481, 10956, 47482, INT32_MIN, INT32_MAX, 20500, -1, INT32_MAX - 1, INT32_MAX - 30};
    return draw(random, 4) == 0 ? (int32_t)draw(random, 70000) : days[draw(random, 11)];
}

static int32_t pick_cents(source *random) {
    static const int32_t cents[] = {0, 1, -1, 100000000, 100000001, -100000000, INT32_MIN, INT32_MAX, 43737, 7289};
    return cents[draw(random, 10)];
}

static uint32_t pick_length(source *random, uint32_t limit) {
    uint32_t mode = draw(random, 8);
    if (mode == 0) return 0;
    if (mode == 1) return limit;
    if (mode == 2) return limit > 0 ? limit - 1u : 0;
    if (mode == 3 && !random->kit) return limit + 1u;
    return draw(random, limit + 1u);
}

static void fill_text(source *random, unsigned char *where, uint32_t length) {
    static const char alphabet[] = "abcXYZ0129-_ /.\xd0\xaf";
    for (uint32_t index = 0; index < length; index++) where[index] = (unsigned char)alphabet[draw(random, sizeof alphabet - 1u)];
}

static uint32_t pick_code(source *random, uint8_t field, char *where) {
    static const char *const eiks[] = {"204123454", "2041234540008", "20412345A", "175032867", "", ""};
    static const char *const ibans[] = {"BG31XMPL96611012345678", "BG70XMPL96611087654321", "bg31XMPL96611012345678", "", "BG31"};
    static const char *const bics[] = {"XMPLBGSF", "XMPLBGSF001", "xmplbgsf", "", "XMP1BGSF"};
    const char *text = field == 2 ? eiks[draw(random, 6)] : field == 4 ? ibans[draw(random, 5)] : bics[draw(random, 5)];
    size_t length = strlen(text);
    if (length > 0 && draw(random, 6) == 0) length--;
    memcpy(where, text, length);
    return (uint32_t)length;
}

static uint32_t build_file(source *random) {
    invoices_file_added fact;
    uint32_t path = pick_length(random, INVOICES_PATH_MAX);
    uint32_t drive = pick_length(random, INVOICES_DRIVE_ID_MAX);
    memset(&fact, 0, sizeof fact);
    fact.invoice = pick_invoice(random);
    fact.size = draw(random, 5) == 0 ? UINT32_MAX : 100 + draw(random, 1000);
    fact.modified_utc = (int64_t)draw(random, 4) * 1000000000;
    bench_checksum(draw(random, 4), fact.checksum);
    fact.path_len = (uint16_t)path;
    fact.drive_id_len = (uint16_t)drive;
    fact.mime = (uint8_t)(1 + draw(random, 5));
    fact.text_missing = (uint8_t)draw(random, 4);
    memcpy(payload, &fact, sizeof fact);
    fill_text(random, payload + sizeof fact, path + drive);
    return (uint32_t)sizeof fact + path + drive - (draw(random, 24) == 0 && !random->kit && path + drive > 0 ? 1u : 0u);
}

static uint32_t build_reading(source *random) {
    invoices_reading_set fact;
    uint32_t lengths[4] = {pick_length(random, 120), pick_length(random, 32), pick_length(random, 14), pick_length(random, 160)};
    memset(&fact, 0, sizeof fact);
    fact.invoice = pick_invoice(random);
    fact.issued_day = pick_day(random);
    fact.tax_day = pick_day(random);
    fact.due_day = pick_day(random);
    fact.net_cents = pick_cents(random);
    fact.vat_cents = pick_cents(random);
    fact.gross_cents = pick_cents(random);
    fact.currency = (uint16_t)(draw(random, 3) == 0 ? 975 : draw(random, 2) == 0 ? 978 : draw(random, 1000));
    fact.review = (uint16_t)draw(random, 65536);
    fact.supplier_len = (uint16_t)lengths[0];
    fact.number_len = (uint16_t)lengths[1];
    fact.vat_no_len = (uint16_t)lengths[2];
    fact.note_len = (uint16_t)lengths[3];
    fact.outcome = (uint8_t)(1 + draw(random, 5));
    fact.kind = (uint8_t)draw(random, 5);
    fact.method = (uint8_t)draw(random, 5);
    fact.flags = (uint8_t)draw(random, 4);
    fact.text_missing = (uint8_t)draw(random, 32);
    fact.eik_len = (uint8_t)pick_code(random, 2, fact.eik);
    fact.bic_len = (uint8_t)pick_code(random, 5, fact.bic);
    fact.iban_len = (uint8_t)pick_code(random, 4, fact.iban);
    for (uint32_t index = 0; index < INVOICES_FIELDS; index++) fact.confidence[index] = (uint8_t)draw(random, 101);
    memcpy(payload, &fact, sizeof fact);
    fill_text(random, payload + sizeof fact, lengths[0] + lengths[1] + lengths[2] + lengths[3]);
    return (uint32_t)sizeof fact + lengths[0] + lengths[1] + lengths[2] + lengths[3];
}

static uint32_t build_corrected(source *random) {
    invoices_corrected fact;
    uint32_t lengths[3] = {pick_length(random, 120), pick_length(random, 32), pick_length(random, 14)};
    memset(&fact, 0, sizeof fact);
    fact.invoice = pick_invoice(random);
    fact.person = 1 + draw(random, 9);
    fact.issued_day = pick_day(random);
    fact.tax_day = pick_day(random);
    fact.due_day = pick_day(random);
    fact.net_cents = pick_cents(random);
    fact.vat_cents = pick_cents(random);
    fact.gross_cents = pick_cents(random);
    fact.fields = (uint16_t)(draw(random, 3) == 0 ? 65535 : 1 + draw(random, 65535));
    fact.currency = (uint16_t)(draw(random, 2) == 0 ? 975 : draw(random, 1000));
    fact.supplier_len = (uint16_t)lengths[0];
    fact.number_len = (uint16_t)lengths[1];
    fact.vat_no_len = (uint16_t)lengths[2];
    fact.kind = (uint8_t)draw(random, 5);
    fact.method = (uint8_t)draw(random, 5);
    fact.flags = (uint8_t)draw(random, 2);
    fact.text_missing = (uint8_t)draw(random, 32);
    fact.eik_len = (uint8_t)pick_code(random, 2, fact.eik);
    fact.bic_len = (uint8_t)pick_code(random, 5, fact.bic);
    fact.iban_len = (uint8_t)pick_code(random, 4, fact.iban);
    memcpy(payload, &fact, sizeof fact);
    fill_text(random, payload + sizeof fact, lengths[0] + lengths[1] + lengths[2]);
    return (uint32_t)sizeof fact + lengths[0] + lengths[1] + lengths[2];
}

static uint32_t build_text_set(source *random) {
    static const uint8_t fields[] = {1, 3, 6, 17, 18, 19, 20, 2, 0, 21};
    invoices_text_set fact;
    uint32_t length = random->kit ? 1 + draw(random, INVOICES_PATH_MAX) : draw(random, INVOICES_PATH_MAX + 2u);
    memset(&fact, 0, sizeof fact);
    fact.invoice = pick_invoice(random);
    fact.field = fields[draw(random, 10)];
    fact.text_bytes = (uint16_t)length;
    memcpy(payload, &fact, sizeof fact);
    fill_text(random, payload + sizeof fact, length);
    return (uint32_t)sizeof fact + length;
}

static uint32_t build_marked(source *random) {
    invoices_marked fact;
    uint32_t length = pick_length(random, INVOICES_NOTE_MAX);
    memset(&fact, 0, sizeof fact);
    fact.invoice = pick_invoice(random);
    fact.person = 1 + draw(random, 9);
    fact.note_len = (uint16_t)length;
    fact.text_missing = (uint8_t)draw(random, 2);
    memcpy(payload, &fact, sizeof fact);
    fill_text(random, payload + sizeof fact, length);
    return (uint32_t)sizeof fact + length;
}

static uint32_t build_payment(source *random) {
    invoices_payment_set fact;
    uint32_t length = pick_length(random, INVOICES_NOTE_MAX);
    memset(&fact, 0, sizeof fact);
    fact.invoice = pick_invoice(random);
    fact.reference = draw(random, 4) == 0 ? UINT32_MAX : draw(random, 6);
    fact.person = 1 + draw(random, 9);
    fact.note_len = (uint16_t)length;
    fact.paid_by = (uint8_t)draw(random, 4);
    fact.text_missing = (uint8_t)draw(random, 2);
    memcpy(payload, &fact, sizeof fact);
    fill_text(random, payload + sizeof fact, length);
    return (uint32_t)sizeof fact + length;
}

static uint32_t build_rejected(source *random) {
    invoices_rejected fact = bench_rejection(pick_invoice(random));
    memcpy(payload, &fact, sizeof fact);
    return (uint32_t)sizeof fact;
}

static const uint16_t kinds[7] = {INVOICES_FILE_ADDED, INVOICES_READING_SET, INVOICES_CORRECTED, INVOICES_TEXT_SET,
                                  INVOICES_MARKED, INVOICES_PAYMENT_SET, INVOICES_REJECTED};

static uint32_t build_fact(source *random, uint16_t kind) {
    switch (kind) {
    case INVOICES_FILE_ADDED: return build_file(random);
    case INVOICES_READING_SET: return build_reading(random);
    case INVOICES_CORRECTED: return build_corrected(random);
    case INVOICES_TEXT_SET: return build_text_set(random);
    case INVOICES_MARKED: return build_marked(random);
    case INVOICES_PAYMENT_SET: return build_payment(random);
    default: return build_rejected(random);
    }
}

static int64_t pick_time(source *random) {
    static const int64_t times[] = {INT64_MIN, 0, 1781000000000000, -1000000, INT64_MAX, 1};
    return draw(random, 5) == 0 ? times[draw(random, 6)] : 1781000000000000 + (int64_t)draw(random, 100) * 1000000;
}

static uint32_t fixed_bytes_of(uint16_t kind) {
    switch (kind) {
    case INVOICES_FILE_ADDED: return (uint32_t)sizeof(invoices_file_added);
    case INVOICES_READING_SET: return (uint32_t)sizeof(invoices_reading_set);
    case INVOICES_CORRECTED: return (uint32_t)sizeof(invoices_corrected);
    case INVOICES_TEXT_SET: return (uint32_t)sizeof(invoices_text_set);
    case INVOICES_MARKED: return (uint32_t)sizeof(invoices_marked);
    case INVOICES_PAYMENT_SET: return (uint32_t)sizeof(invoices_payment_set);
    default: return (uint32_t)sizeof(invoices_rejected);
    }
}

static uint32_t skew_length(source *random, uint16_t kind, uint32_t length) {
    if (draw(random, 2) == 0 && length > fixed_bytes_of(kind)) return length - 1u;
    return length < PAYLOAD_BYTES ? length + 1u : length;
}

static void run_op(source *random, money_invoices_slice *actual) {
    uint16_t kind = draw(random, 8) == 0 ? INVOICES_REJECTED : kinds[draw(random, 7)];
    bench_raw raw = {.kind = kind, .length = 0, .time_us = pick_time(random), .bytes = payload};
    model_fact fact;
    raw.length = build_fact(random, kind);
    if (!random->kit && draw(random, 20) == 0) raw.length = skew_length(random, kind, raw.length);
    fact = (model_fact){.kind = raw.kind, .length = raw.length, .time_us = raw.time_us, .bytes = payload};
    if (random->kit) {
        require(bench_fold_raw(raw.kind, payload, raw.length, raw.time_us) == EVTEST_OK);
    } else {
        bench_direct_raw_into(actual, &raw);
    }
    money_invoices_model_apply(&fact);
    random->next = model_image()->n_records < MONEY_INVOICES_CAP ? model_image()->n_records + 1u : MONEY_INVOICES_CAP;
}

static void standard_facts(source *random) {
    for (uint32_t index = 0; index < 12; index++) {
        uint16_t kind = index < 4 ? INVOICES_FILE_ADDED : kinds[1 + draw(random, 6)];
        model_fact fact = {.kind = kind, .length = 0, .time_us = 1781000000000000, .bytes = payload};
        random->next = index < 4 ? index + 1u : 1 + draw(random, 4);
        fact.length = build_fact(random, kind);
        money_invoices_model_apply(&fact);
    }
}

static void garble(source *random, money_invoices_slice *image) {
    image->n_ibans = draw(random, 2) == 0 ? UINT32_MAX : MONEY_INVOICES_IBANS_CAP - 1u;
    image->text_used = draw(random, 2) == 0 ? UINT32_MAX : MONEY_INVOICES_POOL_BYTES - 20u;
    image->n_refused = UINT32_MAX - 1u;
    image->n_rejected = UINT32_MAX - 1u;
    image->records[1].text[0] = (money_invoices_text){.offset = MONEY_INVOICES_POOL_BYTES - 3u, .length = 9, .capacity = 255};
    image->records[2].text[3] = (money_invoices_text){.offset = UINT32_MAX, .length = 200, .capacity = 200};
    image->records[0].iban = UINT16_MAX;
    image->ibans[0].length = UINT8_MAX;
}

static void fill_table(money_invoices_slice *image) {
    for (uint32_t entry = 0; entry < MONEY_INVOICES_IBANS_CAP; entry++) {
        memcpy(image->ibans[entry].iban, "BG31XMPL96611012345678", 22);
        image->ibans[entry].iban[21] = (char)('0' + entry % 10u);
        image->ibans[entry].iban[20] = (char)('0' + entry / 10u % 10u);
        image->ibans[entry].iban[19] = (char)('0' + entry / 100u % 10u);
        image->ibans[entry].iban[18] = (char)('0' + entry / 1000u);
        image->ibans[entry].length = 22;
    }
    image->n_ibans = MONEY_INVOICES_IBANS_CAP;
}

static void build_preset(uint32_t choice, money_invoices_slice *image) {
    source random = {.state = 0x9E3779B97F4A7C15ull + choice, .next = 1, .kit = false};
    memset(image, 0, sizeof *image);
    money_invoices_model_start(image);
    if (choice >= 3) standard_facts(&random);
    memcpy(image, model_image(), sizeof *image);
    if (choice == 5 || choice == 7) garble(&random, image);
    if (choice == 6) image->n_records = UINT32_MAX;
    if (choice == 8) image->n_records = MONEY_INVOICES_CAP;
    if (choice == 9) fill_table(image);
    if (choice == 4) image->text_used = MONEY_INVOICES_POOL_BYTES - 40u;
}

static const money_invoices_slice *preset_of(uint32_t choice) {
    if (!preset_ready[choice]) {
        build_preset(choice, &presets[choice]);
        preset_ready[choice] = true;
    }
    return &presets[choice];
}

static void probe(const money_invoices_slice *actual, uint64_t state) {
    source random = {.state = state | 1u, .next = 1, .kit = false};
    money_invoices_link link = {.request_status = (uint8_t)draw(&random, 4), .entry_live = (uint8_t)draw(&random, 2)};
    int32_t today = pick_day(&random);
    for (uint32_t invoice = 0; invoice <= 5; invoice++) {
        require(money_invoices_state_of(actual, invoice) == model_state(invoice));
        require(money_invoices_due_day(actual, invoice) == model_due_day(invoice));
        require(money_invoices_gross_cents(actual, invoice) == money_invoices_model_gross(invoice));
        require(money_invoices_pay_state(actual, invoice, &link) == money_invoices_model_pay_state(invoice, &link));
        require(money_invoices_should_notify(actual, invoice, today, &link) == model_should_notify(invoice, today, &link));
        require(((money_invoices_problems(actual, invoice) & MONEY_INVOICES_PROBLEM_TOTALS) != 0) == model_totals_differ(invoice));
    }
}

static void compare(const money_invoices_slice *actual) {
    require(memcmp(actual, model_image(), sizeof *actual) == 0);
    probe(actual, model_image()->n_rejected + (uint64_t)model_image()->text_used * 7919u);
}

static uint64_t seed_of(const uint8_t *data) {
    uint64_t value;
    memcpy(&value, data, sizeof value);
    return value | 1u;
}

static void run_ops(const uint8_t *data, size_t size, bool kit) {
    size_t count = size < HEADER_BYTES ? 0 : (size - HEADER_BYTES) / OP_BYTES;
    source random = {.state = seed_of(data), .next = 1, .kit = kit};
    if (count > OP_MAX) count = OP_MAX;
    for (size_t index = 0; index < count; index++) {
        random.state ^= seed_of(data + HEADER_BYTES + index * OP_BYTES) * 0x2545F4914F6CDD1Dull;
        run_op(&random, &actual_direct);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t header[HEADER_BYTES] = {0};
    bool kit;
    const money_invoices_slice *preset;
    memcpy(header, data, size < HEADER_BYTES ? size : HEADER_BYTES);
    kit = header[0] % KIT_ONE_IN == 0u;
    preset = preset_of(header[1] % PRESETS);
    money_invoices_model_start(preset);
    memcpy(&actual_direct, preset, sizeof actual_direct);
    if (kit) {
        require(money_invoices_bench_open());
        require(money_invoices_bench_preset(preset));
    }
    run_ops(size < HEADER_BYTES ? header : data, size < HEADER_BYTES ? HEADER_BYTES : size, kit);
    if (!kit) {
        compare(&actual_direct);
        return 0;
    }
    compare(bench_slice());
    require(money_invoices_bench_refold());
    compare(bench_slice());
    return 0;
}
