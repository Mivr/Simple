#include <stdlib.h>
#include <string.h>

#include "systems/money/books/planner/tests/planner_fuzz.h"

enum { MODEL_ERA_DAYS = 146097, MODEL_SHIFT_DAYS = 719468, MODEL_YEAR_DAYS = 365, MODEL_NO_MATCH = 0 };

static const int64_t MODEL_AMOUNT_MAX = 10000000000;

void planner_fuzz_require(bool held) {
    if (!held) abort();
}

uint8_t planner_fuzz_byte(fuzz_cursor *cursor) {
    if (cursor->position >= cursor->size) return 0;
    return cursor->data[cursor->position++];
}

uint32_t fuzz_word(fuzz_cursor *cursor) {
    uint32_t value = 0;
    for (uint32_t index = 0; index < 4u; index++) value = value << 8 | planner_fuzz_byte(cursor);
    return value;
}

int64_t planner_fuzz_wide(fuzz_cursor *cursor) {
    uint64_t value = (uint64_t)fuzz_word(cursor) << 32 | fuzz_word(cursor);
    int64_t signed_value;
    memcpy(&signed_value, &value, sizeof signed_value);
    return signed_value;
}

int64_t fuzz_cents(fuzz_cursor *cursor) {
    static const int64_t edges[] = {0, 1, -1, 10000000000, -10000000000, 10000000001, -10000000001, INT64_MAX,
                                    INT64_MIN, INT64_MIN + 1};
    uint8_t pick = planner_fuzz_byte(cursor);
    if (pick < 16u) return edges[pick % (sizeof edges / sizeof edges[0])];
    if (pick < 32u) return planner_fuzz_wide(cursor);
    return -(int64_t)(fuzz_word(cursor) % 5000000u) - 1;
}

int32_t fuzz_extreme_day(fuzz_cursor *cursor) {
    static const int32_t edges[] = {INT32_MIN, INT32_MAX, 0, -1, 10956, 10957, 47481, 47482};
    uint8_t pick = planner_fuzz_byte(cursor);
    if (pick < 64u) return edges[pick % (sizeof edges / sizeof edges[0])];
    if (pick < 96u) return (int32_t)fuzz_word(cursor);
    return MODEL_FIRST_DAY + (int32_t)(fuzz_word(cursor) % (MODEL_DAYS + 400u)) - 200;
}

int32_t model_month_first(int32_t day) {
    int64_t shifted = (int64_t)day + MODEL_SHIFT_DAYS;
    int64_t era = (shifted >= 0 ? shifted : shifted - (MODEL_ERA_DAYS - 1)) / MODEL_ERA_DAYS;
    int64_t of_era = shifted - era * MODEL_ERA_DAYS;
    int64_t year_of_era = (of_era - of_era / 1460 + of_era / 36524 - of_era / (MODEL_ERA_DAYS - 1)) / MODEL_YEAR_DAYS;
    int64_t day_of_year = of_era - (MODEL_YEAR_DAYS * year_of_era + year_of_era / 4 - year_of_era / 100);
    int64_t month_index = (5 * day_of_year + 2) / 153;
    int64_t day_of_month = day_of_year - (153 * month_index + 2) / 5;
    return (int32_t)((int64_t)day - day_of_month);
}

void planner_model_reset(model_world *model) {
    memset(model, 0, sizeof *model);
}

bool planner_model_closed(const model_world *model, int32_t day) {
    int32_t month = model_month_first(day);
    for (uint32_t index = 0; index < model->n_closed; index++) {
        if (model->closed[index] == month) return true;
    }
    return false;
}

bool planner_model_close(model_world *model, int32_t month_day) {
    if (planner_model_closed(model, month_day)) return true;
    if (model->n_closed >= MODEL_MONTHS) return false;
    model->closed[model->n_closed++] = month_day;
    return true;
}

bool model_add_line(model_world *model, int64_t cents, int32_t day) {
    model_line *line;
    if (model->n_lines >= MODEL_LINES) return false;
    line = &model->lines[model->n_lines++];
    memset(line, 0, sizeof *line);
    line->cents = cents;
    line->day = day;
    return true;
}

static model_answer model_refused(uint8_t refusal, uint8_t reopens, uint32_t match, uint32_t total) {
    model_answer answer = {.outcome = BOOKS_OUTCOME_REFUSED, .refusal = refusal, .reopens = reopens, .reserved = 0,
                           .match = match, .total = total};
    return answer;
}

static model_answer model_done(uint32_t match, uint32_t total) {
    model_answer answer = model_refused(PLANNER_FAIL_NONE, 0, match, total);
    answer.outcome = BOOKS_OUTCOME_DONE;
    return answer;
}

static bool model_held(const model_line *line, model_answer *answer) {
    if (line->cents == INT64_MIN) *answer = model_refused(PLANNER_FAIL_HELD, 0, MODEL_NO_MATCH, 1);
    else if (line->cents != 0 && line->match != MODEL_NO_MATCH) *answer = model_refused(PLANNER_FAIL_HELD, 0, line->match, 1);
    else if (line->voided != 0u) *answer = model_refused(PLANNER_FAIL_VOIDED, 0, MODEL_NO_MATCH, 1);
    else return false;
    return true;
}

model_answer model_fee_match(const model_world *model, uint32_t ref) {
    const model_line *line = ref >= 1u && ref <= model->n_lines ? &model->lines[ref - 1u] : NULL;
    model_answer answer = model_done(model->n_matches + 1u, 3);
    if (line == NULL) return model_refused(PLANNER_FAIL_UNUSABLE, 0, MODEL_NO_MATCH, 1);
    if (planner_model_closed(model, line->day)) return model_refused(PLANNER_FAIL_CLOSED, 0, MODEL_NO_MATCH, 1);
    if (model_held(line, &answer)) return answer;
    if (line->cents == 0) return model_refused(PLANNER_FAIL_UNUSABLE, 0, MODEL_NO_MATCH, 1);
    if (line->cents > 0) return model_refused(PLANNER_FAIL_SIGN, 0, MODEL_NO_MATCH, 1);
    if (line->cents < -MODEL_AMOUNT_MAX) {
        return model_refused(PLANNER_FAIL_REJECTED, BOOKS_RECON_REJECT_BAD_FIELD, MODEL_NO_MATCH, 2);
    }
    return answer;
}

model_answer model_given_match(const model_world *model, uint32_t ref, int64_t given) {
    const model_line *line = ref >= 1u && ref <= model->n_lines ? &model->lines[ref - 1u] : NULL;
    model_answer answer = model_fee_match(model, ref);
    if (line == NULL || (answer.outcome == BOOKS_OUTCOME_REFUSED && answer.refusal < PLANNER_FAIL_SIGN)) return answer;
    if (line->cents > INT64_MAX - given || line->cents + given != 0) {
        return model_refused(PLANNER_FAIL_UNBALANCED, 0, MODEL_NO_MATCH, 1);
    }
    return model_done(model->n_matches + 1u, 3);
}

model_answer model_void_line(const model_world *model, uint32_t ref) {
    const model_line *line = ref >= 1u && ref <= model->n_lines ? &model->lines[ref - 1u] : NULL;
    if (line == NULL) return model_refused(PLANNER_FAIL_REJECTED, BOOKS_BANKBOOK_REJECT_UNKNOWN, MODEL_NO_MATCH, 2);
    if (line->match != MODEL_NO_MATCH) return model_refused(PLANNER_FAIL_IN_MATCH, 0, line->match, 1);
    if (line->voided != 0u) return model_refused(PLANNER_FAIL_ALREADY_VOIDED, 0, MODEL_NO_MATCH, 1);
    if (planner_model_closed(model, line->day)) {
        return model_refused(PLANNER_FAIL_REJECTED, BOOKS_BANKBOOK_REJECT_CLOSED, MODEL_NO_MATCH, 2);
    }
    return model_done(MODEL_NO_MATCH, 2);
}

model_answer model_unmatch(const model_world *model, uint32_t match) {
    uint32_t ref;
    if (match == 0u || match > model->n_matches) {
        return model_refused(PLANNER_FAIL_REJECTED, BOOKS_RECON_REJECT_UNKNOWN, match, 2);
    }
    if (model->dissolved[match] != 0u) return model_refused(PLANNER_FAIL_DISSOLVED, 0, match, 1);
    ref = model->match_line[match];
    if (planner_model_closed(model, model->lines[ref - 1u].day)) return model_refused(PLANNER_FAIL_CLOSED, 0, match, 1);
    return model_done(match, 2);
}

void planner_model_apply(model_world *model, uint16_t kind, uint32_t ref, const model_answer *answer) {
    if (answer->outcome != BOOKS_OUTCOME_DONE) return;
    if (kind == BOOKS_MATCH && model->n_matches < MODEL_MATCHES) {
        model->n_matches++;
        model->match_line[model->n_matches] = ref;
        model->lines[ref - 1u].match = model->n_matches;
    }
    if (kind == BOOKS_VOID) model->lines[ref - 1u].voided = 1;
    if (kind == BOOKS_UNMATCH) {
        model->dissolved[ref] = 1;
        model->lines[model->match_line[ref] - 1u].match = MODEL_NO_MATCH;
    }
}
