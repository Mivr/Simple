#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argnum/argnum.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argtext/argtext.h"
#include "systems/money/money/ask_cash/src/ask_cash_glue.h"

static const char *const ask_cash_count_names[] = {"date", "pieces", "coins", "total", "book_difference", "note"};
static const char *const ask_cash_denominations[] = {"500", "200", "100", "50", "20", "10", "5", "2", "1"};

static const args_keys ask_cash_denomination_keys = {.names = ask_cash_denominations, .count = MONEY_DENOMINATIONS,
                                                     .echo = ARGS_ECHO_NONE, .before = NULL, .after = NULL};

static const args_field ask_cash_pieces_field = {
    .name = "pieces", .missing = NULL,
    .wrong = "pieces: give an object from denomination (500, 200, 100, 50, 20, 10, 5, 2, 1) to a whole number of "
             "pieces from 0 to 9999.",
    .bad = NULL, .low = 0, .high = MONEY_PIECES_MAX};

static const args_field ask_cash_coins_field = {
    .name = "coins", .missing = NULL, .wrong = "coins: give euro as a number from 0 to 100000 with at most two decimals.",
    .bad = NULL, .low = 0, .high = MONEY_COUNT_MAX_CENTS};

static const args_field ask_cash_total_field = {
    .name = "total", .missing = NULL, .wrong = "total: give euro as a number from 0 to 100000 with at most two decimals.",
    .bad = NULL, .low = 0, .high = MONEY_COUNT_MAX_CENTS};

static const args_field ask_cash_settle_field = {.name = "book_difference", .missing = NULL,
                                                 .wrong = "book_difference: give true or false.", .bad = NULL,
                                                 .low = 0, .high = 0};

static const args_field ask_cash_count_note_field = {
    .name = "note", .missing = NULL, .wrong = "note: give at most 768 bytes of text without line breaks.", .bad = NULL,
    .low = 0, .high = MONEY_NOTE_MAX};

typedef struct ask_cash_counted {
    bool pieces_given;
    bool coins_given;
    bool total_given;
    bool settle;
    int64_t total_cents;
    core_str_t note;
} ask_cash_counted;

static void ask_cash_pieces(const ask_cash_run *run, money_ledger_count *request, ask_cash_counted *counted) {
    argpick_map map = {.keys = &ask_cash_denomination_keys};
    if (argpick_pieces(run->reader, &ask_cash_pieces_field, &map) != ARGS_GIVEN) return;
    counted->pieces_given = true;
    for (uint32_t index = 0; index < map.used; index++) {
        uint8_t slot = map.pairs[index].index;
        if (slot < MONEY_DENOMINATIONS) request->pieces[slot] = (uint16_t)map.pairs[index].amount;
    }
}

static void ask_cash_amounts(const ask_cash_run *run, money_ledger_count *request, ask_cash_counted *counted) {
    int64_t coins = 0;
    counted->coins_given = argnum_euro_7(run->reader, &ask_cash_coins_field, &coins) == ARGS_GIVEN;
    request->coins_cents = (int32_t)coins;
    counted->total_given = argnum_euro_7(run->reader, &ask_cash_total_field, &counted->total_cents) == ARGS_GIVEN;
    counted->settle = true;
    ask_cash_flag(run, &ask_cash_settle_field, &counted->settle);
    (void)argtext_printable(run->reader, &ask_cash_count_note_field, &counted->note);
}

static int64_t ask_cash_pieces_sum(const money_ledger_count *request) {
    int64_t sum = request->coins_cents;
    for (uint8_t slot = 0; slot < MONEY_DENOMINATIONS; slot++) {
        sum += (int64_t)request->pieces[slot] * money_ledger_shared_denomination_cents[slot];
    }
    return sum;
}

static void ask_cash_mismatch(const ask_cash_run *run, int64_t total, int64_t sum) {
    char storage[ASK_CASH_LINE_BYTES];
    core_buf_t line;
    (void)core_buf_init(&line, storage, sizeof storage);
    ask_cash_put(&line, "total: ");
    ask_cash_put_cents(&line, total);
    ask_cash_put(&line, " does not match the pieces and coins, which make ");
    ask_cash_put_cents(&line, sum);
    ask_cash_put(&line, ".");
    ask_cash_fail_line(run, &line);
}

static void ask_cash_settle(const ask_cash_run *run, money_ledger_count *request, const ask_cash_counted *counted) {
    int64_t sum = ask_cash_pieces_sum(request);
    if (!counted->pieces_given && !counted->coins_given && !counted->total_given) {
        args_fail(run->reader, "give pieces, coins or total.");
    } else if (!counted->pieces_given && !counted->coins_given) {
        request->counted_cents = (int32_t)counted->total_cents;
    } else if (sum > MONEY_COUNT_MAX_CENTS) {
        args_fail(run->reader, "pieces, coins: together above 100000.00.");
    } else if (counted->total_given && counted->total_cents != sum) {
        ask_cash_mismatch(run, counted->total_cents, sum);
    } else {
        request->counted_cents = (int32_t)sum;
        request->flags = LEDGER_SHARED_COUNT_HAS_PIECES;
    }
}

void ask_cash_count(ask_cash_run *run) {
    money_ledger_count request;
    ask_cash_counted counted = {.settle = true};
    memset(&request, 0, sizeof request);
    (void)ask_cash_keys(run, ask_cash_count_names, 6);
    if (ask_cash_write_date(run, NULL, &request.night) == ARGS_ABSENT) request.night = run->tonight;
    if (!args_failing(run->reader)) (void)ask_cash_write_night_ok(run, request.night);
    ask_cash_pieces(run, &request, &counted);
    ask_cash_amounts(run, &request, &counted);
    if (!args_failing(run->reader)) ask_cash_settle(run, &request, &counted);
    if (args_failing(run->reader)) {
        ask_cash_refuse(run);
        return;
    }
    if (counted.settle) request.flags = (uint8_t)(request.flags | LEDGER_SHARED_COUNT_SETTLE);
    ask_cash_send_count(run, &request, counted.note);
}
