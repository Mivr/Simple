#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/ask_cash/tests/ask_cash_model.h"

enum { FIRST_DAY = 0, LAST_DAY = 84005, DAY_SECONDS = 86400, UTC_OFFSET = 7200, RANGE_MOST = 366 };

static const char listing_rule[] = ": give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.";

static const char *const words[4][11] = {
    {"", "in", "out"},
    {"", "income", "expense", "refund", "transfer", "correction", "opening"},
    {"", "operations", "supplies", "materials", "delivery_handling", "supplier_delivery", "transport_waste",
     "staff_advance", "owner_transfer", "pass_through", "count_reconciliation"},
    {"", "door", "bar"},
};

static const char category_refusal[] =
    "category: give one of operations, supplies, materials, delivery_handling, supplier_delivery, transport_waste, "
    "staff_advance, owner_transfer, pass_through, count_reconciliation.";

static const char *const word_refusals[4] = {
    "direction: give in or out.",
    "kind: give one of income, expense, refund, transfer, correction, opening.",
    category_refusal,
    "till: give door or bar.",
};

void model_start(model_line *line) {
    line->used = 0;
    line->bytes[0] = '\0';
}

void ask_cash_model_put_bytes(model_line *line, const char *bytes, size_t length) {
    if (length == 0u || line->used + length >= sizeof line->bytes) return;
    memcpy(line->bytes + line->used, bytes, length);
    line->used += length;
    line->bytes[line->used] = '\0';
}

void ask_cash_model_put(model_line *line, const char *text) {
    ask_cash_model_put_bytes(line, text, strlen(text));
}

void ask_cash_model_put_u64(model_line *line, uint64_t value) {
    char digits[24];
    size_t place = sizeof digits - 1u;
    digits[place] = '\0';
    do {
        digits[--place] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value != 0u);
    ask_cash_model_put(line, digits + place);
}

void ask_cash_model_put_date(model_line *line, int64_t day) {
    char text[16] = {0};
    int32_t clamped = day < FIRST_DAY ? FIRST_DAY : (day > LAST_DAY ? LAST_DAY : (int32_t)day);
    ask_cash_model_put_bytes(line, text, eutime_day_to_text(clamped, text, sizeof text));
}

void ask_cash_model_put_cents(model_line *line, int64_t cents) {
    uint64_t magnitude = cents < 0 ? 0u - (uint64_t)cents : (uint64_t)cents;
    char fraction[4] = {'.', (char)('0' + magnitude % 100u / 10u), (char)('0' + magnitude % 10u), '\0'};
    if (cents < 0) ask_cash_model_put(line, "-");
    ask_cash_model_put_u64(line, magnitude / 100u);
    ask_cash_model_put(line, fraction);
}

void model_put_local_time(model_line *line, int64_t utc) {
    int64_t last = (int64_t)LAST_DAY * DAY_SECONDS;
    int64_t clamped = utc < 0 ? 0 : (utc > last ? last : utc);
    int64_t local = clamped + eutime_offset_s(clamped, UTC_OFFSET);
    int64_t second = local % DAY_SECONDS;
    char clock[6] = {(char)('0' + second / 36000), (char)('0' + second / 3600 % 10), ':',
                     (char)('0' + second % 3600 / 600), (char)('0' + second % 600 / 60), '\0'};
    ask_cash_model_put_date(line, local / DAY_SECONDS);
    ask_cash_model_put(line, " ");
    ask_cash_model_put(line, clock);
}

const model_pick *model_value(const model_run *run, uint8_t key) {
    return run->call->values[key];
}

void ask_cash_model_fail(model_run *run, const char *text) {
    if (run->failed) return;
    run->failed = true;
    model_start(&run->failure);
    ask_cash_model_put(&run->failure, text);
}

void model_fail_line(model_run *run, const model_line *line) {
    ask_cash_model_fail(run, line->bytes);
}

void model_emit(model_run *run, uint16_t kind, const void *fixed, size_t fixed_bytes) {
    run->want->kind = kind;
    memcpy(run->want->payload, fixed, fixed_bytes);
    run->want->bytes = (uint32_t)fixed_bytes;
}

void model_emit_tail(model_run *run, const char *bytes, size_t length) {
    if (length == 0u) return;
    memcpy(run->want->payload + run->want->bytes, bytes, length);
    run->want->bytes += (uint32_t)length;
}

void ask_cash_model_refuse(model_run *run) {
    money_answered_cash_books books = {.call = *run->prefix, .text_bytes = (uint16_t)run->failure.used,
                                       .outcome = MONEY_BOOKS_BAD_ARGUMENTS};
    money_answered_cash_write write = {.call = *run->prefix, .text_bytes = (uint16_t)run->failure.used,
                                       .outcome = MONEY_WRITE_BAD_ARGUMENTS};
    if (run->call->tool >= MONEY_TOOL_ADD_CASH_ENTRY) model_emit(run, MONEY_ANSWERED_CASH_WRITE, &write, sizeof write);
    else model_emit(run, MONEY_ANSWERED_CASH_BOOKS, &books, sizeof books);
    model_emit_tail(run, run->failure.bytes, run->failure.used);
}

bool model_text_fits(const char *text, size_t low, size_t high) {
    size_t length = strlen(text);
    if (length < low || length > high) return false;
    for (size_t index = 0; index < length; index++) {
        unsigned char symbol = (unsigned char)text[index];
        if (symbol < 0x20u || symbol == 0x7fu) return false;
    }
    return true;
}

bool model_flag(model_run *run, uint8_t key, bool fallback) {
    const model_pick *pick = model_value(run, key);
    static model_line line;
    if (pick->shape == MODEL_GOOD) return pick->number != 0;
    if (pick->shape == MODEL_ABSENT) return fallback;
    model_start(&line);
    ask_cash_model_put(&line, key == KEY_SETTLE ? "book_difference" : "before_count");
    ask_cash_model_put(&line, ": give true or false.");
    model_fail_line(run, &line);
    return fallback;
}

int32_t model_write_night(model_run *run, const char *missing, bool *given) {
    const model_pick *pick = model_value(run, KEY_DATE);
    *given = pick->shape == MODEL_GOOD;
    if (pick->shape == MODEL_ABSENT && missing != NULL) ask_cash_model_fail(run, missing);
    if (pick->shape == MODEL_WRONG) ask_cash_model_fail(run, run->late.bytes);
    return *given ? (int32_t)pick->number : 0;
}

bool model_write_night_ok(model_run *run, int32_t night) {
    if (night >= MONEY_NIGHT_MIN && night <= MONEY_NIGHT_MAX && night <= run->tonight) return true;
    ask_cash_model_fail(run, run->late.bytes);
    return false;
}

static uint8_t word_set(uint8_t key) {
    if (key == KEY_DIRECTION) return 0;
    if (key == KEY_KIND) return 1;
    return key == KEY_CATEGORY ? 2 : 3;
}

bool model_word(model_run *run, uint8_t key, uint8_t *value) {
    const model_pick *pick = model_value(run, key);
    uint8_t set = word_set(key);
    if (pick->shape == MODEL_ABSENT) return false;
    for (uint8_t index = 1; pick->shape == MODEL_GOOD && index < 11u && words[set][index] != NULL; index++) {
        if (strcmp(words[set][index], pick->text) != 0) continue;
        *value = index;
        return true;
    }
    ask_cash_model_fail(run, word_refusals[set]);
    return false;
}

const char *model_kind_name(uint8_t kind) {
    return kind < 7u ? words[1][kind] : "";
}

static void listing_night(model_run *run, uint8_t key, const char *missing, int32_t *night) {
    const model_pick *pick = model_value(run, key);
    static model_line line;
    if (pick->shape == MODEL_GOOD) *night = (int32_t)pick->number;
    if (pick->shape == MODEL_ABSENT && missing != NULL) ask_cash_model_fail(run, missing);
    if (pick->shape != MODEL_WRONG) return;
    model_start(&line);
    ask_cash_model_put(&line, key == KEY_FROM ? "from_date" : (key == KEY_TO ? "to_date" : "date"));
    ask_cash_model_put(&line, listing_rule);
    model_fail_line(run, &line);
}

static int32_t clamp_night(int64_t night) {
    if (night < MONEY_NIGHT_MIN) return MONEY_NIGHT_MIN;
    return night > MONEY_NIGHT_MAX ? MONEY_NIGHT_MAX : (int32_t)night;
}

static void range_fits(model_run *run, int32_t first, int32_t last) {
    static model_line line;
    if (last < first) ask_cash_model_fail(run, "to_date: must not be before from_date.");
    if (last < first || (int64_t)last - first + 1 <= RANGE_MOST) return;
    model_start(&line);
    ask_cash_model_put(&line, "from_date, to_date: the range holds ");
    ask_cash_model_put_u64(&line, (uint64_t)((int64_t)last - first + 1));
    ask_cash_model_put(&line, " nights; at most 366.");
    model_fail_line(run, &line);
}

static void range(model_run *run, int32_t span, bool required, money_answered_cash_books *answered) {
    int32_t first = INT32_MIN;
    int32_t last = INT32_MIN;
    listing_night(run, KEY_FROM, required ? "from_date: required." : NULL, &first);
    listing_night(run, KEY_TO, required ? "to_date: required." : NULL, &last);
    if (last == INT32_MIN) last = clamp_night(run->tonight);
    if (first == INT32_MIN) first = clamp_night((int64_t)last - span);
    range_fits(run, first, last);
    answered->first_night = first;
    answered->last_night = last;
}

static void offset(model_run *run, int64_t most, money_answered_cash_books *answered) {
    const model_pick *pick = model_value(run, KEY_OFFSET);
    static model_line line;
    if (pick->shape == MODEL_ABSENT) return;
    if (pick->shape == MODEL_GOOD && pick->number >= 0 && pick->number <= most) {
        answered->offset = (uint32_t)pick->number;
        return;
    }
    model_start(&line);
    ask_cash_model_put(&line, "offset: give a whole number from 0 to ");
    ask_cash_model_put_u64(&line, (uint64_t)most);
    ask_cash_model_put(&line, ".");
    model_fail_line(run, &line);
}

static int64_t offset_most(uint16_t tool) {
    if (tool == MONEY_TOOL_LIST_CASH_LEDGER) return 6656;
    return tool == MONEY_TOOL_GET_CASH_SUMMARY ? 366 : 512;
}

static void ranged(model_run *run, uint16_t tool, money_answered_cash_books *answered) {
    range(run, tool == MONEY_TOOL_LIST_CASH_COUNTS ? 365 : 6, tool == MONEY_TOOL_GET_CASH_SUMMARY, answered);
    if (tool == MONEY_TOOL_LIST_CASH_LEDGER) {
        (void)model_word(run, KEY_KIND, &answered->kind);
        (void)model_word(run, KEY_CATEGORY, &answered->category);
        (void)model_word(run, KEY_DIRECTION, &answered->direction);
    }
    offset(run, offset_most(tool), answered);
}

static void books(model_run *run) {
    money_answered_cash_books answered = {.call = *run->prefix, .outcome = MONEY_BOOKS_READ};
    uint16_t tool = run->call->tool;
    if (run->call->unknown) ask_cash_model_fail(run, "unknown argument: x.");
    if (tool == MONEY_TOOL_GET_CASH_BALANCE) {
        listing_night(run, KEY_DATE, NULL, &answered.night);
        answered.night_given = model_value(run, KEY_DATE)->shape == MODEL_GOOD ? 1u : 0u;
    } else {
        ranged(run, tool, &answered);
    }
    if (run->failed) ask_cash_model_refuse(run);
    else model_emit(run, MONEY_ANSWERED_CASH_BOOKS, &answered, sizeof answered);
}

static void begin(model_run *run) {
    int64_t now = run->world->time_us == INT64_MIN ? 0 : run->world->time_us / 1000000;
    run->tonight = eutime_night(now, UTC_OFFSET);
    model_start(&run->late);
    ask_cash_model_put(&run->late, "date: give a night as YYYY-MM-DD between 2000-01-01 and the current night, ");
    ask_cash_model_put_date(&run->late, run->tonight);
    ask_cash_model_put(&run->late, ".");
}

void ask_cash_model_expect_of(const model_call *call, const call_request *prefix, const model_world *world, model_expect *want) {
    static model_run run;
    memset(&run, 0, sizeof run);
    run.call = call;
    run.world = world;
    run.prefix = prefix;
    run.want = want;
    memset(want, 0, sizeof *want);
    begin(&run);
    if (call->tool < MONEY_TOOL_ADD_CASH_ENTRY) books(&run);
    else if (call->tool == MONEY_TOOL_ADD_CASH_ENTRY) ask_cash_model_add(&run);
    else if (call->tool == MONEY_TOOL_VOID_CASH_ENTRY) model_void(&run);
    else if (call->tool == MONEY_TOOL_RECORD_CASH_COUNT) ask_cash_model_count(&run);
    else model_till(&run);
}
