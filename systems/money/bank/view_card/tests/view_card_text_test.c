#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_card/tests/view_card_bench.h"

enum { NOTE_BYTES = 20, NOTES = 13, PIECE_BYTES = 52, PIECES = 6, ALL_BYTES = 256, NAME_BYTES = 312 };

static bool put_note(uint32_t seed, const unsigned char *bytes, size_t length) {
    bank_wallet_txn txn;
    memset(&txn, 0, sizeof txn);
    memcpy(txn.txn_id, &seed, sizeof seed);
    txn.created_utc = card_local("2026-11-20", 9, 0) + seed;
    txn.amount_cents = 100;
    txn.balance_after_cents = 100;
    txn.wallet = 100000000001u;
    txn.text_len = (uint8_t)length;
    memcpy(txn.text, bytes, length);
    return card_put_txn(&txn);
}

static void t_user_texts_are_written_as_banktool_wrote_them(ctest_t *test) {
    bank_answered_card answered = card_wallet_query(false, NULL, NULL);
    unsigned char everything[ALL_BYTES];
    bool is_error = true;
    for (size_t value = 0; value < ALL_BYTES; value++) everything[value] = (unsigned char)value;
    CHECK(test, card_open() && card_balance(100000000001u, 100, VIEW_CARD_CURRENCY_EUR, 1));
    for (uint32_t note = 0; note < NOTES; note++) {
        size_t length = ALL_BYTES - note * NOTE_BYTES < NOTE_BYTES ? ALL_BYTES - note * NOTE_BYTES : NOTE_BYTES;
        CHECK(test, put_note(note + 1u, everything + note * NOTE_BYTES, length));
    }
    (void)card_text(&answered, &is_error);
    for (uint32_t note = 0; note < NOTES; note++) {
        size_t length = ALL_BYTES - note * NOTE_BYTES < NOTE_BYTES ? ALL_BYTES - note * NOTE_BYTES : NOTE_BYTES;
        CHECK(test, card_has_bytes(everything + note * NOTE_BYTES, length));
    }
}

static void t_beneficiary_names_are_written_byte_for_byte(ctest_t *test) {
    bank_answered_card answered = card_wallet_query(false, NULL, NULL);
    unsigned char everything[NAME_BYTES];
    bool is_error = true;
    for (size_t value = 0; value < NAME_BYTES; value++) everything[value] = (unsigned char)value;
    CHECK(test, card_open());
    CHECK(test, card_payee(card_ice_id, card_ice_iban, "x", "y", false));
    CHECK(test, card_payee(card_sound_id, card_sound_iban, "x", "y", false));
    CHECK(test, card_payee(card_stools_id, card_other_iban, "x", "y", false));
    for (size_t slot = 0; slot < 3; slot++) {
        memcpy(card_wallet()->payees[slot].friendly, everything + slot * 2u * PIECE_BYTES, PIECE_BYTES);
        memcpy(card_wallet()->payees[slot].name, everything + (slot * 2u + 1u) * PIECE_BYTES, PIECE_BYTES);
        card_wallet()->payees[slot].friendly_len = PIECE_BYTES;
        card_wallet()->payees[slot].name_len = PIECE_BYTES;
    }
    (void)card_text(&answered, &is_error);
    for (size_t piece = 0; piece < PIECES; piece++) CHECK(test, card_has_bytes(everything + piece * PIECE_BYTES, PIECE_BYTES));
}

static void t_an_argument_error_text_gets_a_line_feed(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-20");
    CHECK(test, card_open());
    CHECK(test, card_refuses(&answered, "date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.",
                             "date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"));
    answered = card_wallet_query(false, "2026-11-20", "2026-11-19");
    CHECK(test, card_refuses(&answered, "to_date: must not be before from_date.", "to_date: must not be before from_date.\n"));
}

static void t_an_unknown_argument_text_is_shown_as_carried(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-20");
    CHECK(test, card_open());
    CHECK(test, card_refuses(&answered, "unknown argument: sort.", "unknown argument: sort.\n"));
    CHECK(test, card_refuses(&answered, "unknown argument: ??.", "unknown argument: ??.\n"));
}

static void t_the_internal_failure_text_is_the_old_one(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-20");
    CHECK(test, card_open());
    answered.outcome = BANK_OUTCOME_BROKEN;
    CHECK(test, card_broken_reply(&answered, "the bank tools are not available.", false));
}

static void t_a_read_is_not_an_error(ctest_t *test) {
    bank_answered_card answered = card_night("2026-11-20");
    bool is_error = true;
    CHECK(test, card_open());
    CHECK_EQ_STR(test, card_text(&answered, &is_error), "Night 2026-11-20 (Friday): no card payments on either side.\n");
    CHECK(test, !is_error);
}

CTEST_SUITE("view_card_text",
            {"user_texts_are_written_as_banktool_wrote_them", t_user_texts_are_written_as_banktool_wrote_them},
            {"beneficiary_names_are_written_byte_for_byte", t_beneficiary_names_are_written_byte_for_byte},
            {"an_argument_error_text_gets_a_line_feed", t_an_argument_error_text_gets_a_line_feed},
            {"an_unknown_argument_text_is_shown_as_carried", t_an_unknown_argument_text_is_shown_as_carried},
            {"the_internal_failure_text_is_the_old_one", t_the_internal_failure_text_is_the_old_one},
            {"a_read_is_not_an_error", t_a_read_is_not_an_error})
