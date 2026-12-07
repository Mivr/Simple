#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/view_card/tests/view_card_bench.h"
#include "systems/money/bank/view_card/tests/view_card_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { TAIL_CAP = 120, PAIRS_MAX = 40, LONE_MAX = 30, POKE_MAX = 12, KIT_EVERY = 64, BULK_EVERY = 256, BULK_MAX = 1100 };

typedef struct cursor {
    const uint8_t *data;
    size_t size;
    size_t index;
} cursor;

typedef struct fuzz_call {
    bank_answered_card answered;
    const uint8_t *tail;
    uint32_t tail_bytes;
    int64_t time_us;
} fuzz_call;

static const int64_t extremes_wide[] = {0, 1, -1, 99, INT64_MAX, INT64_MIN, 4102480799, 86400000000, INT32_MAX, INT32_MIN};
static const int32_t amounts[] = {0, 1, 100, 1500, 2200, 10000000, 10000001, INT32_MAX, INT32_MIN, -1};
static const char *const dates[] = {"2026-11-27", "2026-11-28", "2026-11-29", "2026-11-30", "2026-12-01"};
static const uint8_t small[] = {0, 1, 2, 3, 4, 5, 6, 7, 255};

static uint8_t next_byte(cursor *source) {
    return source->index < source->size ? source->data[source->index++] : 0;
}

static uint32_t next_pick(cursor *source, size_t count) {
    return (uint32_t)(next_byte(source) % count);
}

static uint32_t next_word(cursor *source) {
    uint32_t value = 0;
    for (int shift = 0; shift < 32; shift += 8) value |= (uint32_t)next_byte(source) << shift;
    return value;
}

static int64_t wide_of(cursor *source) {
    if (next_byte(source) % 3u == 0) return extremes_wide[next_pick(source, sizeof extremes_wide / sizeof extremes_wide[0])];
    return (int64_t)((uint64_t)next_word(source) << 32 | next_word(source));
}

static void seed_pairs(cursor *source) {
    uint32_t pairs = next_byte(source) % PAIRS_MAX;
    for (uint32_t slot = 0; slot < pairs; slot++) {
        int64_t moment = card_local(dates[next_pick(source, 5)], 20 + (int32_t)next_pick(source, 4), (int32_t)next_pick(source, 60));
        int32_t cents = amounts[next_pick(source, 5)] + (int32_t)next_pick(source, 3);
        int64_t shift = next_byte(source) % 4u == 0 ? (int64_t)next_byte(source) * 20 : 30;
        bank_cardpay_sale sale = card_sale_of(100u + slot, moment + shift, cents);
        sale.tip_cents = next_byte(source) % 6u == 0 ? 50 : 0;
        sale.status = next_byte(source) % 8u == 0 ? small[next_pick(source, 7)] : BANK_SALE_FINISHED;
        sale.flags = next_byte(source) % 8u == 0 ? small[next_pick(source, 4)] : BANK_SALE_TILL;
        (void)card_put_sale(&sale);
        (void)card_receipt(100u + slot, moment, cents, next_byte(source) % 4u == 0 ? 100 : 0);
    }
}

static void seed_lone(cursor *source) {
    uint32_t lone = next_byte(source) % LONE_MAX;
    for (uint32_t slot = 0; slot < lone; slot++) {
        int64_t moment = card_local(dates[next_pick(source, 5)], 19 + (int32_t)next_pick(source, 6), (int32_t)next_pick(source, 60));
        if (next_byte(source) % 2u == 0) (void)card_sale(400u + slot, moment, amounts[next_pick(source, 6)] + 1);
        else (void)card_receipt(400u + slot, moment, amounts[next_pick(source, 6)] + 1, 0);
    }
}

static void seed_bulk(cursor *source, uint32_t run) {
    uint32_t count = run % BULK_EVERY == 0u ? 150u + next_word(source) % (BULK_MAX - 150u) : 0u;
    for (uint32_t slot = 0; slot < count; slot++) {
        int64_t moment = card_local("2026-11-29", 13, 0) + (int64_t)slot * 41;
        (void)card_sale(1000u + slot, moment, 101 + (int32_t)(slot % 977u));
        if (slot % 7u == 0) (void)card_receipt(2000u + slot, moment + 40, 50000 + (int32_t)slot, 0);
    }
}

static void seed_marks(cursor *source) {
    if (next_byte(source) % 2u == 0) (void)card_viva_up_to(card_local(dates[next_pick(source, 5)], 12 + (int32_t)next_pick(source, 8), 0));
    if (next_byte(source) % 2u == 0) (void)card_receipts_up_to(card_local(dates[next_pick(source, 5)], 12 + (int32_t)next_pick(source, 8), 0));
}

static void seed_wallet(cursor *source) {
    static const char *const names[] = {"", "Ice supplier", "Sound rental", "\x01\x7f\xff abc", "A very long friendly name of a beneficiary 12345"};
    uint32_t wallets = next_byte(source) % 4u;
    uint32_t payees = next_byte(source) % 6u;
    uint32_t txns = next_byte(source) % 8u == 0 ? 51u + next_byte(source) % 40u : next_byte(source) % 6u;
    for (uint32_t slot = 0; slot < wallets; slot++) {
        int64_t cents = (int64_t)amounts[next_pick(source, 8)] * 3;
        uint16_t currency = next_byte(source) % 3u == 0 ? 975 : VIEW_CARD_CURRENCY_EUR;
        (void)card_balance(100000000001u + slot, cents, currency, next_byte(source) % 2u);
    }
    for (uint32_t slot = 0; slot < payees; slot++) {
        char account[40];
        memcpy(account, "00000000-0000-4000-8000-000000000000", 37);
        account[7] = (char)('1' + slot);
        const char *iban = next_byte(source) % 2u ? card_ice_iban : card_other_iban;
        (void)card_payee(account, iban, names[next_pick(source, 5)], names[next_pick(source, 5)]);
        if (next_byte(source) % 3u == 0) (void)card_payee_flagged(account, iban, BANK_BENEFICIARY_ARCHIVED);
    }
    for (uint32_t slot = 0; slot < txns; slot++) {
        (void)card_txn(1u + slot, card_local(dates[next_pick(source, 4)], 8, 0) + slot * 60, (int64_t)amounts[next_pick(source, 8)] * 2,
                       names[next_pick(source, 5)]);
    }
}

static void poke_bank(cursor *source) {
    money_bank_bank *bank = card_bank();
    uint32_t nights = bank->n_nights < MONEY_BANK_NIGHTS_CAP ? bank->n_nights : 0;
    uint32_t kept = bank->n_kept < MONEY_BANK_KEPT_CAP ? bank->n_kept : 0;
    uint8_t pick = next_byte(source) % 8u;
    if (pick < 5u && nights > 0) {
        money_bank_night *night = &bank->night[next_byte(source) % nights];
        int64_t *fields[] = {&night->amount_cents, &night->tip_cents, &night->other_cents, &night->not_counted_cents, &night->commission_cents};
        *fields[pick] = wide_of(source);
    } else if (pick == 5u && kept > 0) {
        bank->kept[next_word(source) % kept].ins_utc = wide_of(source);
    } else if (pick == 6u && kept > 0) {
        bank->kept[next_word(source) % kept].amount_cents = amounts[next_pick(source, 10)];
    } else {
        bank->taken_up_to_utc = wide_of(source);
    }
}

static void poke_sales(cursor *source) {
    money_sales_shared_sales *sales = card_sales();
    uint32_t nights = sales->n_nights < MONEY_SALES_SHARED_NIGHTS_CAP ? sales->n_nights : 0;
    uint32_t kept = sales->n_kept < MONEY_SALES_SHARED_KEPT_CAP ? sales->n_kept : 0;
    uint8_t pick = next_byte(source) % 6u;
    if (pick < 2u && nights > 0) {
        money_sales_shared_night *night = &sales->nights[next_byte(source) % nights];
        if (pick == 0u) night->card_cents = wide_of(source);
        else night->tip_cents = wide_of(source);
    } else if (pick == 2u && kept > 0) {
        sales->kept[next_word(source) % kept].complete_utc = wide_of(source);
    } else if (pick == 3u && kept > 0) {
        sales->kept[next_word(source) % kept].card_cents = amounts[next_pick(source, 10)];
    } else {
        sales->taken_up_to_utc = wide_of(source);
    }
}

static void poke_balance(cursor *source) {
    wallet_book *book = card_wallet();
    uint32_t wallets = book->n_wallets < WALLET_WALLETS_CAP ? book->n_wallets : 0;
    uint8_t pick = next_byte(source) % 4u;
    bank_wallet_balance *balance = &book->wallets[wallets > 0 ? next_byte(source) % wallets : 0];
    int64_t *fields[] = {&balance->amount_cents, &balance->available_cents, &balance->overdraft_cents, &balance->changed_utc};
    if (wallets > 0) *fields[pick] = wide_of(source);
}

static void poke_txn(cursor *source) {
    wallet_book *book = card_wallet();
    uint32_t txns = book->n_txns < WALLET_TXNS_CAP ? book->n_txns : 0;
    bank_wallet_txn *txn = &book->txns[txns > 0 ? next_word(source) % txns : 0];
    if (txns == 0) return;
    if (next_byte(source) % 2u == 0) txn->amount_cents = wide_of(source);
    else txn->text_len = small[next_pick(source, 9)];
}

static void poke_wallet(cursor *source) {
    wallet_book *book = card_wallet();
    uint32_t payees = book->n_payees < WALLET_PAYEES_CAP ? book->n_payees : 0;
    uint8_t pick = next_byte(source) % 4u;
    if (pick == 0u) poke_balance(source);
    else if (pick == 1u) poke_txn(source);
    else if (pick == 2u && payees > 0) book->payees[next_byte(source) % payees].name_len = small[next_pick(source, 9)];
    else book->n_wallets = next_byte(source) % 3u == 0 ? small[next_pick(source, 9)] : book->n_wallets;
}

static void poke_every_night(cursor *source) {
    money_bank_bank *bank = card_bank();
    money_sales_shared_sales *sales = card_sales();
    int64_t value = next_byte(source) % 2u == 0 ? INT64_MAX : INT64_MIN;
    for (uint32_t slot = 0; slot < bank->n_nights && slot < MONEY_BANK_NIGHTS_CAP; slot++) bank->night[slot].amount_cents = value;
    for (uint32_t slot = 0; slot < sales->n_nights && slot < MONEY_SALES_SHARED_NIGHTS_CAP; slot++) {
        sales->nights[slot].card_cents = next_byte(source) % 2u == 0 ? value : (value == INT64_MAX ? INT64_MIN : INT64_MAX);
    }
}

static void pokes(cursor *source) {
    uint32_t count = next_byte(source) % POKE_MAX;
    if (next_byte(source) % 16u == 0) poke_every_night(source);
    for (uint32_t slot = 0; slot < count; slot++) {
        uint8_t pick = next_byte(source) % 3u;
        if (pick == 0u) poke_bank(source);
        else if (pick == 1u) poke_sales(source);
        else poke_wallet(source);
    }
}

static void answered_range(cursor *source, bank_answered_card *answered) {
    int32_t first = card_day(dates[next_pick(source, 5)]);
    answered->from_day = next_byte(source) % 8u == 0 ? (int32_t)next_word(source) % 50000 : first - (int32_t)next_pick(source, 3);
    answered->to_day = next_byte(source) % 8u == 0 ? (int32_t)next_word(source) % 50000 : first + (int32_t)next_pick(source, 70);
    answered->night = next_byte(source) % 2u == 0 ? card_day(dates[next_pick(source, 5)]) : 0;
    if (next_byte(source) % 16u == 0) answered->night = (int32_t)next_word(source) % 60000;
    answered->offset = next_byte(source) % 4u == 0 ? next_word(source) % 1100u : next_byte(source) % 3u;
    answered->dates_given = next_byte(source) % 8u == 0 ? small[next_pick(source, 9)] : next_byte(source) % 4u;
    answered->include_archived = next_byte(source) % 16u == 0 ? small[next_pick(source, 9)] : next_byte(source) % 2u;
}

static fuzz_call call_of(cursor *source) {
    fuzz_call call = {.answered = card_answered(next_byte(source) % 10u == 0 ? (uint16_t)next_word(source) % 160u : next_byte(source) % 2u)};
    answered_range(source, &call.answered);
    call.answered.outcome = next_byte(source) % 8u == 0 ? next_byte(source) : BANK_OUTCOME_READ;
    call.tail_bytes = next_byte(source) % 6u == 0 ? 1u + next_byte(source) % TAIL_CAP : 0;
    call.time_us = next_byte(source) % 8u == 0 ? wide_of(source) : card_local(dates[3 + next_pick(source, 2)], 14, 30) * 1000000;
    return call;
}

static void require(bool holds) {
    if (!holds) abort();
}

static bool is_wording(const fuzz_call *call) {
    bool known = call->answered.call.ticket.tool <= 1u;
    bool text = call->answered.outcome == BANK_OUTCOME_BAD_ARGUMENTS || call->answered.outcome == BANK_OUTCOME_BROKEN;
    return known && text && call->tail_bytes > 0;
}

static bool is_readable(const fuzz_call *call) {
    bool known = call->answered.call.ticket.tool <= 1u;
    return known && call->answered.outcome == BANK_OUTCOME_READ && call->tail_bytes == 0 && view_card_model_valid_read(&call->answered);
}

static int32_t tonight_of(int64_t time_us) {
    return eutime_night(time_us == INT64_MIN ? 0 : time_us / 1000000, CARD_UTC_OFFSET);
}

static void check_reply(const fuzz_call *call, core_str_t text, bool is_error) {
    model_state state = {.bank = card_bank(), .sales = card_sales(), .wallet = card_wallet(), .tonight = tonight_of(call->time_us)};
    core_str_t expected;
    if (is_wording(call)) {
        require(is_error && text.len == (size_t)call->tail_bytes + 1u && memcmp(text.ptr, call->tail, call->tail_bytes) == 0);
        require(text.ptr[call->tail_bytes] == '\n');
    } else if (is_readable(call)) {
        expected = model_read(&state, &call->answered);
        require(!is_error && text.len == expected.len && memcmp(text.ptr, expected.ptr, text.len) == 0);
    } else {
        require(is_error && text.len == 34u && memcmp(text.ptr, "the bank tools are not available.\n", 34) == 0);
    }
}

static void run_direct(const fuzz_call *call) {
    static card_book book;
    card_direct given = {.tail = (const char *)call->tail, .tail_bytes = call->tail_bytes, .time_us = call->time_us};
    core_str_t text;
    bool is_error = false;
    card_direct_run(&call->answered, &given, &book);
    require(book.commits == 1u && book.reserved_kind == BANK_CALL_REPLY);
    require(card_render_payload(book.bytes, book.reserved_bytes, &text, &is_error));
    check_reply(call, text, is_error);
}

static bool day_in_layout(int32_t day) {
    return day >= 0 && day <= BANK_DAY_MAX;
}

static bool layout_holds(const fuzz_call *call) {
    const bank_answered_card *answered = &call->answered;
    bool days = day_in_layout(answered->night) && day_in_layout(answered->from_day) && day_in_layout(answered->to_day);
    bool flags = answered->dates_given <= BANK_DATES_ALL && answered->include_archived <= 1u;
    bool outcome = answered->outcome >= BANK_OUTCOME_READ && answered->outcome <= BANK_OUTCOME_BROKEN;
    bool time = call->time_us > 0 && call->time_us / 1000000 < 4102480799;
    return days && flags && outcome && answered->offset <= BANK_PAYMENTS_OFFSET_MAX && time;
}

static void run_kit(const fuzz_call *call) {
    core_str_t text;
    bool is_error = false;
    char copy[TAIL_CAP + 1];
    memcpy(copy, call->tail, call->tail_bytes);
    copy[call->tail_bytes] = 0;
    card_set_now(call->time_us / 1000000);
    require(card_deliver(&call->answered, copy, true) == EVTEST_OK);
    require(card_rendered(&text, &is_error));
    check_reply(call, text, is_error);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static uint32_t runs;
    static fuzz_call call;
    static uint8_t tail[TAIL_CAP];
    cursor source = {data, size, 0};
    runs++;
    if (!card_open()) abort();
    seed_pairs(&source);
    seed_lone(&source);
    seed_bulk(&source, runs);
    seed_marks(&source);
    seed_wallet(&source);
    pokes(&source);
    call = call_of(&source);
    for (uint32_t slot = 0; slot < call.tail_bytes; slot++) tail[slot] = (uint8_t)('a' + (slot + next_byte(&source)) % 26u);
    call.tail = tail;
    call.answered.text_bytes = (uint16_t)call.tail_bytes;
    if (runs % KIT_EVERY == 0u && layout_holds(&call)) run_kit(&call);
    else run_direct(&call);
    return 0;
}
