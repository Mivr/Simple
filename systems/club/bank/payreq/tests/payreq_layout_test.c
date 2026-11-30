#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/payreq/tests/prfx.h"

static void t_payloads_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(payreq_request_t), 72);
    CHECK_EQ_U64(test, offsetof(payreq_request_t, requested_utc), 8);
    CHECK_EQ_U64(test, offsetof(payreq_request_t, amount_cents), 16);
    CHECK_EQ_U64(test, offsetof(payreq_request_t, due_day), 20);
    CHECK_EQ_U64(test, offsetof(payreq_request_t, reason_len), 24);
    CHECK_EQ_U64(test, offsetof(payreq_request_t, iban_len), 26);
    CHECK_EQ_U64(test, offsetof(payreq_request_t, iban), 28);
    CHECK_EQ_U64(test, offsetof(payreq_request_t, reserved2), 62);
    CHECK_EQ_U64(test, sizeof(payreq_paid_t), 40);
    CHECK_EQ_U64(test, offsetof(payreq_paid_t, marked_utc), 8);
    CHECK_EQ_U64(test, offsetof(payreq_paid_t, paid_day), 16);
    CHECK_EQ_U64(test, offsetof(payreq_paid_t, paid_by), 20);
    CHECK_EQ_U64(test, offsetof(payreq_paid_t, txn), 24);
    CHECK_EQ_U64(test, sizeof(payreq_cancel_t), 16);
    CHECK_EQ_U64(test, offsetof(payreq_cancel_t, cancelled_utc), 8);
    CHECK_EQ_U64(test, sizeof(payreq_rejected_t), 16);
    CHECK_EQ_U64(test, offsetof(payreq_rejected_t, command), 4);
    CHECK_EQ_U64(test, offsetof(payreq_rejected_t, reason), 6);
}

static void t_slices_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(payreq_record_t), 96);
    CHECK_EQ_U64(test, offsetof(payreq_record_t, closed_utc), 32);
    CHECK_EQ_U64(test, offsetof(payreq_record_t, status), 40);
    CHECK_EQ_U64(test, offsetof(payreq_record_t, iban), 44);
    CHECK_EQ_U64(test, offsetof(payreq_record_t, txn), 80);
    CHECK_EQ_U64(test, offsetof(payreq_slice_t, n_requests), 196608);
    CHECK_EQ_U64(test, sizeof(payreq_slice_t), 196624);
    CHECK_EQ_U64(test, sizeof(payreq_text_t), 148);
    CHECK_EQ_U64(test, offsetof(payreq_text_t, reason), 8);
    CHECK_EQ_U64(test, offsetof(payreq_texts_t, texts), 8);
    CHECK_EQ_U64(test, sizeof(payreq_texts_t), 303112);
    CHECK_EQ_U64(test, PAYREQ_SLICE, 46);
    CHECK_EQ_U64(test, PAYREQ_TEXTS_SLICE, 47);
}

static void t_type_ids_follow_the_contract_table(ctest_t *test) {
    CHECK_EQ_U64(test, PAYREQ_REQUEST, 0x0C10);
    CHECK_EQ_U64(test, PAYREQ_PUT_REASON, 0x0C11);
    CHECK_EQ_U64(test, PAYREQ_MARK_PAID, 0x0C12);
    CHECK_EQ_U64(test, PAYREQ_CANCEL, 0x0C13);
    CHECK_EQ_U64(test, PAYREQ_ADDED, 0x0C50);
    CHECK_EQ_U64(test, PAYREQ_REASON_SET, 0x0C51);
    CHECK_EQ_U64(test, PAYREQ_PAYMENT_MARKED, 0x0C52);
    CHECK_EQ_U64(test, PAYREQ_CANCEL_RECORDED, 0x0C53);
    CHECK_EQ_U64(test, PAYREQ_REJECTED, 0x0C54);
}

static void t_the_type_table_passes_the_event_check(ctest_t *test) {
    size_t row;
    CHECK(test, ev_table_check(payreq_types, payreq_n_types));
    CHECK_EQ_U64(test, payreq_n_types, 9);
    for (row = 0; row < payreq_n_types; row++) {
        uint16_t kind = (uint16_t)(payreq_types[row].id & 0xC0u);
        CHECK_EQ_U64(test, payreq_types[row].cls, kind == CLUB_FACTS_AT ? EV_DURABLE : EV_EPHEMERAL);
        CHECK_EQ_U64(test, payreq_types[row].ver, PAYREQ_TYPE_VERSION);
    }
}

static void t_the_module_has_two_folds_on_its_own_slices(ctest_t *test) {
    CHECK(test, strcmp(payreq_module.name, "payreq") == 0);
    CHECK_EQ_U64(test, payreq_module.n_folds, 2);
    CHECK_EQ_U64(test, payreq_module.folds[0].slice, PAYREQ_SLICE);
    CHECK_EQ_U64(test, payreq_module.folds[0].bytes, sizeof(payreq_slice_t));
    CHECK_EQ_U64(test, payreq_module.folds[0].n_in, 4);
    CHECK_EQ_U64(test, payreq_module.folds[1].slice, PAYREQ_TEXTS_SLICE);
    CHECK_EQ_U64(test, payreq_module.folds[1].bytes, sizeof(payreq_texts_t));
    CHECK_EQ_U64(test, payreq_module.folds[1].n_in, 2);
}

static void t_the_watch_reads_four_slices_and_raises_one_notification(ctest_t *test) {
    const club_reactor_t *watch = &payreq_module.reactors[1];
    CHECK_EQ_U64(test, payreq_module.n_reactors, 2);
    CHECK_EQ_U64(test, payreq_module.reactors[0].max_emit, PAYREQ_MAX_EMIT);
    CHECK_EQ_U64(test, payreq_module.reactors[0].n_in, 4);
    CHECK(test, strcmp(watch->name, "bank.watch") == 0);
    CHECK_EQ_U64(test, watch->n_in, 1);
    CHECK_EQ_U64(test, watch->in[0], CLUB_TICK);
    CHECK_EQ_U64(test, watch->n_reads, 4);
    CHECK_EQ_U64(test, watch->reads[0], PAYREQ_SLICE);
    CHECK_EQ_U64(test, watch->reads[1], CARDPAY_SLICE);
    CHECK_EQ_U64(test, watch->reads[2], SALES_SLICE);
    CHECK_EQ_U64(test, watch->reads[3], NOTIFY_SLICE);
    CHECK_EQ_U64(test, watch->n_emits, 1);
    CHECK_EQ_U64(test, watch->emits[0], NOTIFY_RAISE);
    CHECK_EQ_U64(test, watch->max_emit, 1);
    CHECK_EQ_U64(test, watch->rank, CLUB_RANK_DOMAIN);
}

CTEST_SUITE("payreq_layout",
    {"payloads_are_pinned", t_payloads_are_pinned},
    {"slices_are_pinned", t_slices_are_pinned},
    {"type_ids_follow_the_contract_table", t_type_ids_follow_the_contract_table},
    {"the_type_table_passes_the_event_check", t_the_type_table_passes_the_event_check},
    {"the_module_has_two_folds_on_its_own_slices", t_the_module_has_two_folds_on_its_own_slices},
    {"the_watch_reads_four_slices_and_raises_one_notification",
     t_the_watch_reads_four_slices_and_raises_one_notification})
