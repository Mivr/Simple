#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/notify/alerts/tests/nfx.h"

enum { UNKNOWN_KIND = CLUB_BASE_BANK + 0x03 };

static void t_each_kind_has_its_words_and_subject_words(ctest_t *t) {
    CHECK(t, notify_kind_known(NOTIFY_KIND_PAYMENT_OVERDUE));
    CHECK(t, notify_kind_known(NOTIFY_KIND_CARD_GAP));
    CHECK(t, notify_kind_known(NOTIFY_KIND_ADAPTER_FAILING));
    CHECK(t, notify_kind_known(NOTIFY_KIND_INVOICE_UNPAID));
    CHECK(t, nfx_str_is(notify_kind_words(NOTIFY_KIND_PAYMENT_OVERDUE), "payment overdue"));
    CHECK(t, nfx_str_is(notify_subject_words(NOTIFY_KIND_PAYMENT_OVERDUE), "payment request"));
    CHECK(t, nfx_str_is(notify_kind_words(NOTIFY_KIND_CARD_GAP), "card income gap"));
    CHECK(t, nfx_str_is(notify_subject_words(NOTIFY_KIND_CARD_GAP), "night"));
    CHECK(t, nfx_str_is(notify_kind_words(NOTIFY_KIND_ADAPTER_FAILING), "adapter failing"));
    CHECK(t, nfx_str_is(notify_subject_words(NOTIFY_KIND_ADAPTER_FAILING), "adapter"));
    CHECK(t, nfx_str_is(notify_kind_words(NOTIFY_KIND_INVOICE_UNPAID), "invoice unpaid"));
    CHECK(t, nfx_str_is(notify_subject_words(NOTIFY_KIND_INVOICE_UNPAID), "invoice"));
}

static void t_an_unknown_kind_has_no_words(ctest_t *t) {
    CHECK(t, !notify_kind_known(UNKNOWN_KIND));
    CHECK(t, !notify_kind_known(0));
    CHECK(t, !notify_kind_known(NOTIFY_RAISE));
    CHECK_EQ_U64(t, notify_kind_words(UNKNOWN_KIND).len, 0);
    CHECK(t, notify_kind_words(UNKNOWN_KIND).ptr == NULL);
    CHECK_EQ_U64(t, notify_subject_words(UNKNOWN_KIND).len, 0);
    CHECK(t, notify_subject_words(UNKNOWN_KIND).ptr == NULL);
}

static void t_a_valid_raise_passes_also_with_a_negative_or_zero_amount(ctest_t *t) {
    notify_raise_t raise = nfx_raise(NOTIFY_KIND_CARD_GAP, NFX_NIGHT);
    CHECK(t, notify_raise_ok(&raise));
    raise.amount_cents = -2350;
    CHECK(t, notify_raise_ok(&raise));
    raise.amount_cents = 0;
    raise.night = 0;
    CHECK(t, notify_raise_ok(&raise));
    CHECK(t, !notify_raise_ok(NULL));
}

static void t_each_reserved_byte_of_a_raise_must_be_zero(ctest_t *t) {
    size_t position;
    for (position = 0; position < sizeof(((notify_raise_t *)0)->reserved); position++) {
        notify_raise_t raise = nfx_raise(NOTIFY_KIND_INVOICE_UNPAID, NFX_SUBJECT);
        raise.reserved[position] = 1;
        CHECK(t, !notify_raise_ok(&raise));
    }
}

static void t_a_raise_is_refused_for_each_field_rule(ctest_t *t) {
    notify_raise_t raise = nfx_raise(NOTIFY_KIND_INVOICE_UNPAID, NFX_SUBJECT);
    raise.subsystem = CLUB_BASE_BANK >> 8;
    CHECK(t, !notify_raise_ok(&raise));
    raise = nfx_raise(NOTIFY_KIND_INVOICE_UNPAID, NFX_SUBJECT);
    raise.night = -1;
    CHECK(t, !notify_raise_ok(&raise));
    raise = nfx_raise(NOTIFY_KIND_INVOICE_UNPAID, NFX_SUBJECT);
    raise.raised_utc = 0;
    CHECK(t, !notify_raise_ok(&raise));
    raise = nfx_raise(NOTIFY_KIND_INVOICE_UNPAID, NFX_SUBJECT);
    memset(raise.subject, 0, sizeof raise.subject);
    CHECK(t, !notify_raise_ok(&raise));
    raise = nfx_raise(NOTIFY_KIND_INVOICE_UNPAID, NFX_SUBJECT);
    raise.kind = UNKNOWN_KIND;
    raise.subsystem = UNKNOWN_KIND >> 8;
    CHECK(t, !notify_raise_ok(&raise));
}

static notify_raise_t raise_titled(const char *title, size_t bytes) {
    notify_raise_t raise = nfx_raise(NOTIFY_KIND_INVOICE_UNPAID, NFX_SUBJECT);
    memset(raise.title, 0, sizeof raise.title);
    memcpy(raise.title, title, bytes);
    return raise;
}

static void t_the_title_rules_of_a_raise(ctest_t *t) {
    notify_raise_t raise = raise_titled("", 0);
    CHECK(t, !notify_raise_ok(&raise));
    raise = raise_titled("abcdefghijklmnopqrstuvwxyz012345", 32);
    CHECK(t, notify_raise_ok(&raise));
    raise = raise_titled("Paid\0x", 6);
    CHECK(t, !notify_raise_ok(&raise));
    raise = raise_titled("Bad \xD0 byte", 10);
    CHECK(t, !notify_raise_ok(&raise));
    raise = raise_titled("Tab\there", 8);
    CHECK(t, !notify_raise_ok(&raise));
    raise = raise_titled("Del\x7Fhere", 8);
    CHECK(t, !notify_raise_ok(&raise));
    raise = raise_titled("Фактура 31", strlen("Фактура 31"));
    CHECK(t, notify_raise_ok(&raise));
}

static void t_raise_make_builds_a_complete_signal(ctest_t *t) {
    uint8_t subject[CLUB_ID_BYTES];
    notify_raise_t raise;
    ev_t out;
    nfx_subject(subject, NFX_SUBJECT);
    memset(&out, 0x5A, sizeof out);
    CHECK(t, notify_raise_make(&out, NOTIFY_KIND_INVOICE_UNPAID, 0, NFX_NOW, subject, 41280, nfx_str("Invoice 31")));
    CHECK_EQ_U64(t, out.h.type, NOTIFY_RAISE);
    CHECK_EQ_U64(t, out.h.ver, NOTIFY_TYPE_VERSION);
    CHECK_EQ_U64(t, out.h.corr, 0);
    CHECK_EQ_U64(t, out.h.mono_ms, 0);
    memcpy(&raise, out.p.b, sizeof raise);
    CHECK_EQ_U64(t, raise.kind, NOTIFY_KIND_INVOICE_UNPAID);
    CHECK_EQ_U64(t, raise.subsystem, 0x0E);
    CHECK(t, notify_raise_ok(&raise));
    CHECK_EQ_U64(t, raise.raised_utc, NFX_NOW);
    CHECK_EQ_I64(t, raise.amount_cents, 41280);
    CHECK_EQ_MEM(t, raise.subject, CLUB_ID_BYTES, subject, CLUB_ID_BYTES);
    CHECK_EQ_MEM(t, raise.title, 11, "Invoice 31", 11);
}

static void t_raise_make_cuts_a_cyrillic_title_on_a_character_boundary(ctest_t *t) {
    uint8_t subject[CLUB_ID_BYTES];
    char title[41];
    notify_raise_t raise;
    ev_t out;
    nfx_subject(subject, NFX_SUBJECT);
    title[0] = '1';
    memcpy(title + 1, nfx_cyrillic(19), 38);
    title[39] = '2';
    title[40] = 0;
    CHECK(t, notify_raise_make(&out, NOTIFY_KIND_INVOICE_UNPAID, 0, NFX_NOW, subject, 0, (core_str_t){title, 40}));
    memcpy(&raise, out.p.b, sizeof raise);
    CHECK_EQ_MEM(t, raise.title, 31, title, 31);
    CHECK_EQ_U64(t, raise.title[31], 0);
    CHECK(t, notify_raise_make(&out, NOTIFY_KIND_INVOICE_UNPAID, 0, NFX_NOW, subject, 0, nfx_str(nfx_cyrillic(20))));
    memcpy(&raise, out.p.b, sizeof raise);
    CHECK_EQ_MEM(t, raise.title, 32, nfx_cyrillic(16), 32);
}

static bool make_refuses(uint16_t kind, int32_t night, uint32_t raised_utc, const uint8_t *subject, core_str_t title) {
    ev_t out;
    ev_t before;
    memset(&out, 0x5A, sizeof out);
    before = out;
    if (notify_raise_make(&out, kind, night, raised_utc, subject, 0, title)) return false;
    return memcmp(&out, &before, sizeof out) == 0;
}

static void t_raise_make_refuses_what_raise_ok_refuses_leaving_out_untouched(ctest_t *t) {
    uint8_t subject[CLUB_ID_BYTES];
    uint8_t zero[CLUB_ID_BYTES] = {0};
    nfx_subject(subject, NFX_SUBJECT);
    CHECK(t, make_refuses(UNKNOWN_KIND, 0, NFX_NOW, subject, nfx_str("Title")));
    CHECK(t, make_refuses(NOTIFY_KIND_CARD_GAP, -1, NFX_NOW, subject, nfx_str("Title")));
    CHECK(t, make_refuses(NOTIFY_KIND_CARD_GAP, 0, 0, subject, nfx_str("Title")));
    CHECK(t, make_refuses(NOTIFY_KIND_CARD_GAP, 0, NFX_NOW, zero, nfx_str("Title")));
    CHECK(t, make_refuses(NOTIFY_KIND_CARD_GAP, 0, NFX_NOW, subject, nfx_str("")));
    CHECK(t, make_refuses(NOTIFY_KIND_CARD_GAP, 0, NFX_NOW, subject, (core_str_t){NULL, 0}));
    CHECK(t, make_refuses(NOTIFY_KIND_CARD_GAP, 0, NFX_NOW, subject, nfx_str("Line\nbreak")));
    CHECK(t, make_refuses(NOTIFY_KIND_CARD_GAP, 0, NFX_NOW, subject, (core_str_t){"Zero\0inside", 11}));
    CHECK(t, make_refuses(NOTIFY_KIND_CARD_GAP, 0, NFX_NOW, subject, nfx_str("Bad \xC3")));
    CHECK(t, make_refuses(NOTIFY_KIND_CARD_GAP, 0, NFX_NOW, NULL, nfx_str("Title")));
    CHECK(t, !notify_raise_make(NULL, NOTIFY_KIND_CARD_GAP, 0, NFX_NOW, subject, 0, nfx_str("Title")));
}

CTEST_SUITE("alerts_kinds",
    {"each_kind_has_its_words_and_subject_words", t_each_kind_has_its_words_and_subject_words},
    {"an_unknown_kind_has_no_words", t_an_unknown_kind_has_no_words},
    {"a_valid_raise_passes_also_with_a_negative_or_zero_amount",
     t_a_valid_raise_passes_also_with_a_negative_or_zero_amount},
    {"each_reserved_byte_of_a_raise_must_be_zero", t_each_reserved_byte_of_a_raise_must_be_zero},
    {"a_raise_is_refused_for_each_field_rule", t_a_raise_is_refused_for_each_field_rule},
    {"the_title_rules_of_a_raise", t_the_title_rules_of_a_raise},
    {"raise_make_builds_a_complete_signal", t_raise_make_builds_a_complete_signal},
    {"raise_make_cuts_a_cyrillic_title_on_a_character_boundary",
     t_raise_make_cuts_a_cyrillic_title_on_a_character_boundary},
    {"raise_make_refuses_what_raise_ok_refuses_leaving_out_untouched",
     t_raise_make_refuses_what_raise_ok_refuses_leaving_out_untouched})
