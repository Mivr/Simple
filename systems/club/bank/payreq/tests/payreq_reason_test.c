#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/payreq/tests/prfx.h"

enum { AMOUNT = 18000, SHORT_LEN = 60 };

static const char k_latin[] =
    "Invoice 0000004711 of 2026-05-30, ice and cups for the bar, second delivery of May, order 88, pallet return 3";
static const char k_latin_other[] =
    "Invoice 0000004712 of 2026-05-31, ice and cups for the bar, second delivery of May, order 89, pallet return 4";
static const char k_cyrillic[] = "Плащане по фактура четиристотин и единадесет за лед и чаши, доставка май, бар";
static const char k_sixty[] = "Sound rental for the summer opening night, two speakers, ok";
static const char k_seventy[] = "Sound rental for the summer opening night, two speakers and one desk k";

static prfx_desk_t g_desk;
static ev_t g_out[PRFX_FACTS_CAP];

static uint32_t open_bare(size_t reason_len) {
    payreq_request_t request = prfx_request(AMOUNT, prfx_today() + 3, (uint16_t)reason_len, prfx_iban_de);
    memset(&g_desk, 0, sizeof g_desk);
    if (prfx_run(&g_desk, PAYREQ_REQUEST, &request, sizeof request, g_out) != 1) return 0;
    return g_desk.slice.n_requests;
}

static unsigned put(uint32_t request, const char *text, size_t part) {
    textparts_part_t piece = prfx_part(request, text, part);
    return prfx_run(&g_desk, PAYREQ_PUT_REASON, &piece, sizeof piece, g_out);
}

static unsigned put_piece(const textparts_part_t *piece) {
    return prfx_run(&g_desk, PAYREQ_PUT_REASON, piece, sizeof *piece, g_out);
}

static bool set(unsigned emitted) {
    return emitted == 1 && g_out[0].h.type == PAYREQ_REASON_SET;
}

static bool refused(unsigned emitted, uint32_t request, uint8_t reason) {
    return prfx_refused_with(emitted, g_out, reason) && prfx_rejected(&g_out[0]).request == request &&
           prfx_rejected(&g_out[0]).command == PAYREQ_PUT_REASON;
}

static void t_a_reason_in_three_parts_completes(ctest_t *test) {
    uint32_t request = open_bare(strlen(k_latin));
    CHECK_EQ_U64(test, request, 1);
    CHECK_EQ_U64(test, textparts_count(core_str_from_cstr(k_latin)), 3);
    CHECK(test, set(put(request, k_latin, 0)));
    CHECK(test, !payreq_reason_complete(&g_desk.texts, request));
    CHECK(test, prfx_is(payreq_reason(&g_desk.texts, request), ""));
    CHECK(test, set(put(request, k_latin, 1)));
    CHECK(test, !payreq_reason_complete(&g_desk.texts, request));
    CHECK(test, set(put(request, k_latin, 2)));
    CHECK(test, payreq_reason_complete(&g_desk.texts, request));
    CHECK(test, prfx_is(payreq_reason(&g_desk.texts, request), k_latin));
    CHECK_EQ_U64(test, g_desk.texts.n_refused, 0);
}

static void t_seventy_cyrillic_letters_fill_the_reason(ctest_t *test) {
    uint32_t request;
    CHECK_EQ_U64(test, strlen(k_cyrillic), PAYREQ_REASON_MAX);
    request = open_bare(PAYREQ_REASON_MAX);
    CHECK(test, set(put(request, k_cyrillic, 0)));
    CHECK(test, set(put(request, k_cyrillic, 1)));
    CHECK(test, set(put(request, k_cyrillic, 2)));
    CHECK(test, prfx_is(payreq_reason(&g_desk.texts, request), k_cyrillic));
}

static void t_part_zero_restarts_a_half_received_reason(ctest_t *test) {
    uint32_t request = open_bare(strlen(k_latin));
    CHECK(test, set(put(request, k_latin, 0)));
    CHECK(test, set(put(request, k_latin, 1)));
    CHECK(test, set(put(request, k_latin_other, 0)));
    CHECK(test, refused(put(request, k_latin, 2), request, PAYREQ_REJECT_TEXT_ORDER));
    CHECK(test, set(put(request, k_latin_other, 1)));
    CHECK(test, set(put(request, k_latin_other, 2)));
    CHECK(test, prfx_is(payreq_reason(&g_desk.texts, request), k_latin_other));
}

static void t_a_part_out_of_order_is_text_order(ctest_t *test) {
    uint32_t request = open_bare(strlen(k_latin));
    textparts_part_t piece = prfx_part(request, k_latin, 1);
    CHECK(test, refused(put(request, k_latin, 1), request, PAYREQ_REJECT_TEXT_ORDER));
    CHECK(test, set(put(request, k_latin, 0)));
    CHECK(test, refused(put(request, k_latin, 2), request, PAYREQ_REJECT_TEXT_ORDER));
    piece.n_parts = 4;
    CHECK(test, refused(put_piece(&piece), request, PAYREQ_REJECT_TEXT_ORDER));
    CHECK(test, set(put(request, k_latin, 1)));
    CHECK(test, refused(put(request, k_latin, 1), request, PAYREQ_REJECT_TEXT_ORDER));
}

static void t_a_part_after_completion_is_text_done(ctest_t *test) {
    uint32_t request = open_bare(strlen(k_latin));
    CHECK(test, set(put(request, k_latin, 0)));
    CHECK(test, set(put(request, k_latin, 1)));
    CHECK(test, set(put(request, k_latin, 2)));
    CHECK(test, refused(put(request, k_latin, 2), request, PAYREQ_REJECT_TEXT_DONE));
    CHECK(test, refused(put(request, k_latin_other, 0), request, PAYREQ_REJECT_TEXT_DONE));
    CHECK(test, prfx_is(payreq_reason(&g_desk.texts, request), k_latin));
}

static void t_a_text_longer_than_reason_len_is_text_order(ctest_t *test) {
    uint32_t request = open_bare(SHORT_LEN);
    CHECK_EQ_U64(test, strlen(k_seventy), 70);
    CHECK(test, set(put(request, k_seventy, 0)));
    CHECK(test, refused(put(request, k_seventy, 1), request, PAYREQ_REJECT_TEXT_ORDER));
    CHECK(test, !payreq_reason_complete(&g_desk.texts, request));
}

static void t_a_text_completing_shorter_is_text_order(ctest_t *test) {
    uint32_t request = open_bare(SHORT_LEN);
    CHECK(test, refused(put(request, "Too short", 0), request, PAYREQ_REJECT_TEXT_ORDER));
    CHECK_EQ_U64(test, strlen(k_sixty) + 1, SHORT_LEN);
    CHECK(test, set(put(request, k_sixty, 0)));
    CHECK(test, refused(put(request, k_sixty, 1), request, PAYREQ_REJECT_TEXT_ORDER));
    request = open_bare(strlen(k_sixty));
    CHECK(test, set(put(request, k_sixty, 0)));
    CHECK(test, set(put(request, k_sixty, 1)));
    CHECK(test, prfx_is(payreq_reason(&g_desk.texts, request), k_sixty));
}

static void t_owner_field_and_part_errors_are_bad_field(ctest_t *test) {
    uint32_t request = open_bare(strlen(k_latin));
    textparts_part_t piece = prfx_part(request, k_latin, 0);
    memset(piece.owner, 0, sizeof piece.owner);
    CHECK(test, refused(put_piece(&piece), 0, PAYREQ_REJECT_BAD_FIELD));
    piece = prfx_part(request, k_latin, 0);
    piece.owner[9] = 1;
    CHECK(test, refused(put_piece(&piece), 0, PAYREQ_REJECT_BAD_FIELD));
    piece = prfx_part(request, k_latin, 0);
    piece.field = PAYREQ_FIELD_REASON + 1;
    CHECK(test, refused(put_piece(&piece), request, PAYREQ_REJECT_BAD_FIELD));
    piece = prfx_part(request, k_latin, 2);
    piece.text[piece.len] = 'x';
    CHECK(test, refused(put_piece(&piece), request, PAYREQ_REJECT_BAD_FIELD));
    piece = prfx_part(request, k_latin, 0);
    piece.len = 0;
    CHECK(test, refused(put_piece(&piece), request, PAYREQ_REJECT_BAD_FIELD));
}

static void t_a_part_for_no_such_request_is_unknown(ctest_t *test) {
    uint32_t request = open_bare(strlen(k_latin));
    CHECK(test, refused(put(request + 4, k_latin, 0), request + 4, PAYREQ_REJECT_UNKNOWN));
    CHECK_EQ_U64(test, g_desk.slice.n_rejected, 1);
}

CTEST_SUITE("payreq_reason",
    {"a_reason_in_three_parts_completes", t_a_reason_in_three_parts_completes},
    {"seventy_cyrillic_letters_fill_the_reason", t_seventy_cyrillic_letters_fill_the_reason},
    {"part_zero_restarts_a_half_received_reason", t_part_zero_restarts_a_half_received_reason},
    {"a_part_out_of_order_is_text_order", t_a_part_out_of_order_is_text_order},
    {"a_part_after_completion_is_text_done", t_a_part_after_completion_is_text_done},
    {"a_text_longer_than_reason_len_is_text_order", t_a_text_longer_than_reason_len_is_text_order},
    {"a_text_completing_shorter_is_text_order", t_a_text_completing_shorter_is_text_order},
    {"owner_field_and_part_errors_are_bad_field", t_owner_field_and_part_errors_are_bad_field},
    {"a_part_for_no_such_request_is_unknown", t_a_part_for_no_such_request_is_unknown})
