#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/calendar/cal/cal.h"

rx_wiring_t cfx_wiring(void);
const ev_type_t *cfx_row(uint16_t id);

static void t_payload_sizes_are_fixed(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(cal_event_core_t), 40);
    CHECK_EQ_U64(t, sizeof(cal_event_text_t), 72);
    CHECK_EQ_U64(t, sizeof(cal_brand_t), 72);
    CHECK_EQ_U64(t, sizeof(cal_event_id_t), 16);
    CHECK_EQ_U64(t, sizeof(cal_rejected_t), 24);
}

static void t_core_offsets_are_fixed(ctest_t *t) {
    CHECK_EQ_U64(t, offsetof(cal_event_core_t, id), 0);
    CHECK_EQ_U64(t, offsetof(cal_event_core_t, start_utc), 16);
    CHECK_EQ_U64(t, offsetof(cal_event_core_t, end_utc), 24);
    CHECK_EQ_U64(t, offsetof(cal_event_core_t, brand), 32);
    CHECK_EQ_U64(t, offsetof(cal_event_core_t, extra_brands), 33);
    CHECK_EQ_U64(t, offsetof(cal_event_core_t, status), 34);
    CHECK_EQ_U64(t, offsetof(cal_event_core_t, kind), 35);
    CHECK_EQ_U64(t, offsetof(cal_event_core_t, flags), 36);
    CHECK_EQ_U64(t, offsetof(cal_event_core_t, reserved), 37);
}

static void t_other_offsets_are_fixed(ctest_t *t) {
    CHECK_EQ_U64(t, offsetof(cal_event_text_t, text), 16);
    CHECK_EQ_U64(t, offsetof(cal_brand_t, reserved), 1);
    CHECK_EQ_U64(t, offsetof(cal_brand_t, name), 4);
    CHECK_EQ_U64(t, offsetof(cal_brand_t, url_base), 32);
    CHECK_EQ_U64(t, offsetof(cal_rejected_t, reason), 16);
    CHECK_EQ_U64(t, offsetof(cal_rejected_t, reserved), 17);
}

static void t_type_table_is_valid(ctest_t *t) {
    CHECK_EQ_U64(t, cal_n_types, 11);
    CHECK(t, ev_table_check(cal_types, cal_n_types));
}

static void t_commands_are_ephemeral_facts_durable(ctest_t *t) {
    size_t i;
    for (i = 0; i < cal_n_types; i++) {
        bool is_command = cal_types[i].id >= 0x0100 && cal_types[i].id <= 0x010F;
        bool is_fact = cal_types[i].id >= 0x0110 && cal_types[i].id <= 0x011F;
        CHECK(t, is_command || is_fact);
        CHECK_EQ_U64(t, cal_types[i].cls, is_command ? EV_EPHEMERAL : EV_DURABLE);
        CHECK_EQ_U64(t, cal_types[i].ver, 1);
        CHECK(t, strncmp(cal_types[i].name, "cal.", 4) == 0);
    }
}

static void t_rows_carry_their_payload_size(ctest_t *t) {
    CHECK_EQ_U64(t, cfx_row(CAL_PUT_EVENT)->payload, sizeof(cal_event_core_t));
    CHECK_EQ_U64(t, cfx_row(CAL_EVENT_SET)->payload, sizeof(cal_event_core_t));
    CHECK_EQ_U64(t, cfx_row(CAL_PUT_NAME)->payload, sizeof(cal_event_text_t));
    CHECK_EQ_U64(t, cfx_row(CAL_EVENT_NAMED)->payload, sizeof(cal_event_text_t));
    CHECK_EQ_U64(t, cfx_row(CAL_PUT_SLUG)->payload, sizeof(cal_event_text_t));
    CHECK_EQ_U64(t, cfx_row(CAL_EVENT_SLUGGED)->payload, sizeof(cal_event_text_t));
    CHECK_EQ_U64(t, cfx_row(CAL_PUT_BRAND)->payload, sizeof(cal_brand_t));
    CHECK_EQ_U64(t, cfx_row(CAL_BRAND_SET)->payload, sizeof(cal_brand_t));
    CHECK_EQ_U64(t, cfx_row(CAL_DROP_EVENT)->payload, sizeof(cal_event_id_t));
    CHECK_EQ_U64(t, cfx_row(CAL_EVENT_REMOVED)->payload, sizeof(cal_event_id_t));
    CHECK_EQ_U64(t, cfx_row(CAL_REJECTED)->payload, sizeof(cal_rejected_t));
    CHECK_EQ_STR(t, cfx_row(CAL_PUT_EVENT)->name, "cal.put_event");
    CHECK_EQ_STR(t, cfx_row(CAL_REJECTED)->name, "cal.rejected");
}

static void t_wiring_of_fold_and_rank1_reactor_validates(ctest_t *t) {
    rx_wiring_t w = cfx_wiring();
    rxwire_report_t rep;
    CHECK_EQ_I64(t, rxwire_validate(&w, &rep), RXW_OK);
    CHECK_EQ_U64(t, rep.depth, 2);
    CHECK_EQ_U64(t, rep.fanout, 1);
    CHECK_EQ_U64(t, w.reactors[0].rank, 1);
}

CTEST_SUITE("cal_layout",
    {"payload_sizes_are_fixed", t_payload_sizes_are_fixed},
    {"core_offsets_are_fixed", t_core_offsets_are_fixed},
    {"other_offsets_are_fixed", t_other_offsets_are_fixed},
    {"type_table_is_valid", t_type_table_is_valid},
    {"commands_are_ephemeral_facts_durable", t_commands_are_ephemeral_facts_durable},
    {"rows_carry_their_payload_size", t_rows_carry_their_payload_size},
    {"wiring_of_fold_and_rank1_reactor_validates", t_wiring_of_fold_and_rank1_reactor_validates})
