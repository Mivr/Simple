#include <string.h>

#include "systems/money/money/ask_cash/tests/ask_cash_model.h"

enum { COUNT_MOST = 10000000, ENTRY_MOST_CENTS = 2000000, NOTE_MOST = 768, DENOMINATIONS = 9 };

static const int64_t denomination_cents[DENOMINATIONS] = {50000, 20000, 10000, 5000, 2000, 1000, 500, 200, 100};

typedef struct model_counted {
    bool pieces;
    bool coins;
    bool total;
    int64_t total_cents;
} model_counted;

static void pieces_of(model_run *run, money_ledger_count *request, model_counted *counted) {
    const model_pick *pick = model_value(run, KEY_PIECES);
    if (pick->shape == MODEL_ABSENT) return;
    if (pick->shape == MODEL_WRONG) {
        ask_cash_model_fail(run, "pieces: give an object from denomination (500, 200, 100, 50, 20, 10, 5, 2, 1) to a whole "
                        "number of pieces from 0 to 9999.");
        return;
    }
    counted->pieces = true;
    memcpy(request->pieces, pick->pieces, sizeof request->pieces);
}

static bool euro_of(model_run *run, uint8_t key, int64_t *cents) {
    const model_pick *pick = model_value(run, key);
    if (pick->shape == MODEL_ABSENT) return false;
    if (pick->shape == MODEL_GOOD && pick->number >= 0 && pick->number <= COUNT_MOST) {
        *cents = pick->number;
        return true;
    }
    ask_cash_model_fail(run, key == KEY_COINS ? "coins: give euro as a number from 0 to 100000 with at most two decimals."
                                     : "total: give euro as a number from 0 to 100000 with at most two decimals.");
    return false;
}

static const char *count_note(model_run *run) {
    const model_pick *pick = model_value(run, KEY_NOTE);
    if (pick->shape == MODEL_ABSENT) return "";
    if (pick->shape == MODEL_GOOD && model_text_fits(pick->text, 0, NOTE_MOST)) return pick->text;
    ask_cash_model_fail(run, "note: give at most 768 bytes of text without line breaks.");
    return "";
}

static void mismatch(model_run *run, int64_t total, int64_t sum) {
    static model_line line;
    model_start(&line);
    ask_cash_model_put(&line, "total: ");
    ask_cash_model_put_cents(&line, total);
    ask_cash_model_put(&line, " does not match the pieces and coins, which make ");
    ask_cash_model_put_cents(&line, sum);
    ask_cash_model_put(&line, ".");
    model_fail_line(run, &line);
}

static int64_t sum_of(const money_ledger_count *request) {
    int64_t sum = request->coins_cents;
    for (uint8_t slot = 0; slot < DENOMINATIONS; slot++) sum += request->pieces[slot] * denomination_cents[slot];
    return sum;
}

static void settle(model_run *run, money_ledger_count *request, const model_counted *counted) {
    int64_t sum = sum_of(request);
    if (run->failed) return;
    if (!counted->pieces && !counted->coins && !counted->total) {
        ask_cash_model_fail(run, "give pieces, coins or total.");
    } else if (!counted->pieces && !counted->coins) {
        request->counted_cents = (int32_t)counted->total_cents;
    } else if (sum > COUNT_MOST) {
        ask_cash_model_fail(run, "pieces, coins: together above 100000.00.");
    } else if (counted->total && counted->total_cents != sum) {
        mismatch(run, counted->total_cents, sum);
    } else {
        request->counted_cents = (int32_t)sum;
        request->flags = 1;
    }
}

static void count_night(model_run *run, money_ledger_count *request) {
    bool given = false;
    request->night = model_write_night(run, NULL, &given);
    if (!given && model_value(run, KEY_DATE)->shape == MODEL_ABSENT) request->night = run->tonight;
    (void)model_write_night_ok(run, request->night);
}

static void count_euros(model_run *run, money_ledger_count *request, model_counted *counted) {
    int64_t coins = 0;
    pieces_of(run, request, counted);
    counted->coins = euro_of(run, KEY_COINS, &coins);
    request->coins_cents = (int32_t)coins;
    counted->total = euro_of(run, KEY_TOTAL, &counted->total_cents);
}

void ask_cash_model_count(model_run *run) {
    money_ledger_count request = {.call = *run->prefix};
    model_counted counted = {false, false, false, 0};
    const char *note = "";
    if (run->call->unknown) ask_cash_model_fail(run, "unknown argument: x.");
    count_night(run, &request);
    count_euros(run, &request, &counted);
    bool settles = model_flag(run, KEY_SETTLE, true);
    note = count_note(run);
    settle(run, &request, &counted);
    request.flags = (uint8_t)(request.flags | (settles ? 2u : 0u));
    request.note_bytes = (uint16_t)strlen(note);
    if (run->failed) {
        ask_cash_model_refuse(run);
        return;
    }
    model_emit(run, MONEY_LEDGER_COUNT, &request, sizeof request);
    model_emit_tail(run, note, strlen(note));
}

static void night_text(model_line *line, const char *before, int32_t night, const char *after) {
    ask_cash_model_put(line, before);
    ask_cash_model_put_date(line, night);
    ask_cash_model_put(line, after);
}

static uint8_t refused_night(const money_sales_shared_night *record, int32_t night, model_line *line) {
    if (record == NULL || record->source == MONEY_SOURCE_NONE) {
        night_text(line, "Nothing booked: night ", night, " has no POS receipts.");
        return MONEY_TILL_NO_RECEIPTS;
    }
    if (record->source == MONEY_SOURCE_TOTALS) {
        night_text(line, "Refused: night ", night,
                   " has only imported night totals (bar and door), no cash figure; add its till cash with "
                   "add_cash_entry. Nothing changed.");
        return MONEY_TILL_ONLY_TOTALS;
    }
    if (record->cash_cents > 0) return 0;
    night_text(line, "Nothing booked: the POS receipts of night ", night, " have no cash to book (cash ");
    ask_cash_model_put_cents(line, record->cash_cents);
    ask_cash_model_put(line, ", card ");
    ask_cash_model_put_cents(line, record->card_cents);
    ask_cash_model_put(line, ").");
    return MONEY_TILL_NO_CASH;
}

static uint8_t refused_booking(const model_run *run, int32_t night, uint32_t booked, model_line *line) {
    const money_sales_shared_night *record = money_sales_shared_night_of(run->world->sales, night);
    const money_ledger_shared_record *entry = money_ledger_shared_entry(run->world->ledger, booked);
    uint8_t reason = refused_night(record, night, line);
    if (reason != 0u) return reason;
    if (booked != 0u) {
        night_text(line, "Refused: the till cash of night ", night, " is already booked as entry ");
        ask_cash_model_put_u64(line, booked);
        ask_cash_model_put(line, " (in ");
        ask_cash_model_put_cents(line, entry == NULL ? 0 : entry->amount_cents);
        ask_cash_model_put(line, "); void that entry first to book it again. Nothing changed.");
        return MONEY_TILL_ALREADY_BOOKED;
    }
    if (record->cash_cents <= ENTRY_MOST_CENTS) return 0;
    night_text(line, "Refused: the POS cash of night ", night, " (");
    ask_cash_model_put_cents(line, record->cash_cents);
    ask_cash_model_put(line, ") is more than one entry may hold (20000.00); add it with add_cash_entry in parts. Nothing changed.");
    return MONEY_TILL_TOO_MUCH;
}

static void book_note(const model_run *run, int32_t night, model_line *line) {
    const money_sales_shared_night *record = money_sales_shared_night_of(run->world->sales, night);
    uint64_t receipts = (uint64_t)record->receipts + record->refunds;
    ask_cash_model_put(line, "Cash of ");
    ask_cash_model_put_u64(line, receipts);
    ask_cash_model_put(line, receipts == 1u ? " POS receipt" : " POS receipts");
    night_text(line, " of night ", night, ", refunds subtracted, tips recorded at the POS included.");
    if (money_sales_shared_night_final(run->world->sales, night)) return;
    ask_cash_model_put(line, " Night not final: receipts taken in up to ");
    model_put_local_time(line, money_sales_shared_taken_up_to(run->world->sales));
    ask_cash_model_put(line, ".");
}

static void till_answer(model_run *run, int32_t night, bool before) {
    uint32_t booked = money_ledger_shared_till_entry(run->world->ledger, night);
    money_answered_cash_write answered = {.call = *run->prefix, .night = night, .outcome = MONEY_WRITE_NOT_BOOKED};
    static model_line line;
    model_start(&line);
    answered.reason = refused_booking(run, night, booked, &line);
    if (answered.reason == 0u) {
        model_booking booking = {.night = night, .before = before};
        booking.cash = money_sales_shared_night_of(run->world->sales, night)->cash_cents;
        model_start(&line);
        book_note(run, night, &line);
        booking.note = line.bytes;
        booking.note_len = line.used > NOTE_MOST ? 0u : line.used;
        model_book(run, &booking);
        return;
    }
    if (answered.reason == MONEY_TILL_ALREADY_BOOKED) answered.subject = booked;
    answered.text_bytes = (uint16_t)line.used;
    model_emit(run, MONEY_ANSWERED_CASH_WRITE, &answered, sizeof answered);
    model_emit_tail(run, line.bytes, line.used);
}

void model_till(model_run *run) {
    bool given = false;
    int32_t night = 0;
    if (run->call->unknown) ask_cash_model_fail(run, "unknown argument: x.");
    night = model_write_night(run, "date: required.", &given);
    if (given) (void)model_write_night_ok(run, night);
    bool before = model_flag(run, KEY_BEFORE, false);
    if (run->failed) {
        ask_cash_model_refuse(run);
        return;
    }
    till_answer(run, night, before);
}
