#include <string.h>

#include "systems/money/books/bankbook/tests/bankbook_fuzz.h"

enum { LINE_BYTES = 3, FIRST_LINE_BYTE = 3, STEP_DAYS = 35, SPREAD = 192, SEEDS = 6, NAMES = 4, OTHERS = 3 };

typedef struct fuzz_text {
    const char *text;
    uint8_t kind;
} fuzz_text;

static const fuzz_text names[NAMES] = {
    {"", MODEL_TEXT_VALID},
    {"Seller", MODEL_TEXT_VALID},
    {"Se\xC3ler", MODEL_TEXT_SKIPPED},
    {"Sel\tler", MODEL_TEXT_STOPPED},
};
static const fuzz_text references[OTHERS] = {
    {"", MODEL_TEXT_VALID},
    {"Order 7781", MODEL_TEXT_VALID},
    {"Inv\x01", MODEL_TEXT_STOPPED},
};
static const fuzz_text parties[OTHERS] = {
    {"", MODEL_TEXT_VALID},
    {"XX99TEST0000444455556666", MODEL_TEXT_VALID},
    {"xx99", MODEL_TEXT_STOPPED},
};
static const int64_t amounts[] = {100, -250, 1200, -4000, 0, 100000001, -100000000, 55};
static const uint8_t line_kinds[] = {BENCH_KIND_IN, BENCH_KIND_OUT, 1, 15};
static const int32_t value_offsets[] = {0, 3, -8, 7};

static books_line_put puts[MODEL_BATCH];
static model_texts texts[MODEL_BATCH];
static books_line_result expected[MODEL_BATCH];

static uint8_t byte_at(const fuzz_op *step, size_t index) {
    return index < step->count ? step->bytes[index] : 0u;
}

static int32_t booked_of(const model_book *model, uint16_t statement, uint8_t choice) {
    const model_statement *held = statement >= 1u && statement <= model->n_statements
                                      ? &model->statements[statement - 1u]
                                      : NULL;
    if (held == NULL || choice >= SPREAD || !model_day_ok(held->from_day)) return bankbook_fuzz_day(choice);
    return held->from_day + (int32_t)(choice % STEP_DAYS);
}

static void keep_text(model_texts *kept, uint8_t place, const fuzz_text *text) {
    kept->lengths[place] = (uint8_t)strlen(text->text);
    kept->classes[place] = text->kind;
}

static void build_texts(books_line_put *put, model_texts *kept, uint8_t first, uint8_t third) {
    const fuzz_text *name = &names[(third >> 4) % NAMES];
    const fuzz_text *reference = &references[(first >> 6) % OTHERS];
    const fuzz_text *party = &parties[(third >> 6) % OTHERS];
    bench_texts(put, name->text, reference->text, party->text);
    keep_text(kept, 0, name);
    keep_text(kept, 1, reference);
    keep_text(kept, 2, party);
}

static void build_line(const model_book *model, uint16_t statement, const uint8_t *bytes, uint32_t index) {
    books_line_put *put = &puts[index];
    uint8_t first = bytes[0], second = bytes[1], third = bytes[2];
    bool aggregate = ((second >> 6) & 1u) != 0u;
    bench_line(put, booked_of(model, statement, first), amounts[second % 8u], (uint32_t)((second >> 3) % SEEDS) + 1u);
    put->kind = line_kinds[third % 4u];
    put->value_day = value_offsets[(third >> 2) % 4u] == 0 ? 0 : put->booked_day + value_offsets[(third >> 2) % 4u];
    put->balance_cents = (second >> 7) != 0u ? 5000 : BANKBOOK_NO_BALANCE;
    put->flags = aggregate ? BOOKS_LINE_AGGREGATE : 0u;
    put->rows = aggregate ? 3u : 1u;
    build_texts(put, &texts[index], first, third);
}

static void require_results(uint8_t count) {
    for (uint32_t index = 0; index < count; index++) {
        books_line_result made = bankbook_bench_result(index);
        bankbook_fuzz_require(made.outcome == expected[index].outcome && made.reason == expected[index].reason);
        bankbook_fuzz_require(made.line == expected[index].line && made.stopped_field == expected[index].stopped_field);
        bankbook_fuzz_require(made.amount_cents == expected[index].amount_cents);
        bankbook_fuzz_require(made.booked_day == expected[index].booked_day);
    }
}

void bankbook_fuzz_lines(model_book *model, const fuzz_op *step) {
    uint8_t pick = byte_at(step, 1);
    uint16_t statement = pick == UINT8_MAX ? 0u : (uint16_t)(1u + pick % (model->n_statements + 1u));
    uint8_t count = (uint8_t)(byte_at(step, 2) % MODEL_BATCH + 1u);
    model_batch batch = {.lines = puts, .texts = texts, .count = count, .statement = statement};
    uint8_t bytes[LINE_BYTES];
    uint8_t outcome;
    for (uint32_t index = 0; index < count; index++) {
        for (uint32_t place = 0; place < LINE_BYTES; place++) {
            bytes[place] = byte_at(step, FIRST_LINE_BYTE + index * LINE_BYTES + place);
        }
        build_line(model, statement, bytes, index);
    }
    outcome = model_put_lines(model, &batch, expected);
    bankbook_fuzz_require(bench_put_lines(statement, puts, count) == (outcome == BENCH_NOTHING ? BENCH_ODD : outcome));
    if (outcome == BENCH_NOTHING) bankbook_fuzz_require(bankbook_bench_outputs() == 0u);
    if (outcome != BENCH_NOTHING) require_results(count);
}
