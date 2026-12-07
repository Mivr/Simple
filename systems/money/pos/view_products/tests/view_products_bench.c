#include "systems/money/pos/view_products/tests/view_products_bench.h"

#include <string.h>

enum { AREA_BYTES = 262144, JOURNAL_BYTES = 4194304, STEP_BYTES = 131072, SENT_BYTES = sizeof(pos_answered_products) + VP_TAIL_MAX + 16 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(view_products_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static items_state menu_state;
static items_menu empty_menu;
static evtest_kit kit;

static const ev_instance instances[] = {
    {.module = &items_module, .state = &menu_state, .state_bytes = sizeof menu_state},
    {.module = &view_products_module},
};

static const ev_subsystem subsystem = {.name = "pos", .catalog = &pos_catalog, .instances = instances, .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {POS_PUT_ITEM, &pos_put_item_entry},
    {POS_PUT_ITEM_NAME, &pos_put_item_name_entry},
    {POS_PUT_GROUP, &pos_put_group_entry},
    {POS_PULL_COMPLETE, &pos_pull_complete_entry},
};

bool view_products_vp_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .module = "pos.view_products", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = VP_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool vp_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) {
        opened = view_products_vp_open();
        return opened;
    }
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    return evtest_kit_preset(&kit, "pos.menu", &empty_menu, sizeof empty_menu) == EVTEST_OK;
}

evtest_kit *vp_kit(void) {
    return &kit;
}

const items_menu *vp_image(void) {
    return &menu_state.menu;
}

pos_answered_products vp_answered(uint16_t tool, uint8_t outcome) {
    pos_answered_products answered = {.call = {.ticket = {.conn = 0x1122334455667788u, .person = 0x01020304u, .tool = tool,
                                                          .caller = CALL_CALLER_PERSON},
                                               .starts = 0x0102030405060708u,
                                               .address = {.system = VP_SYSTEM, .slot = VP_SLOT}},
                                      .outcome = outcome};
    return answered;
}

evtest_rc vp_deliver(const pos_answered_products *answered, const unsigned char *tail, uint32_t length) {
    pos_answered_products fixed = *answered;
    evtest_event event = {.kind = POS_ANSWERED_PRODUCTS, .len = (uint32_t)sizeof fixed + length, .payload = sent,
                          .time_us = 1000, .stored = true};
    if (length > VP_TAIL_MAX) return EVTEST_ARG;
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    if (length > 0u) memcpy(sent + sizeof fixed, tail, length);
    return evtest_kit_deliver(&kit, &event);
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    vp_direct_run *run = out->host;
    run->reserves++;
    if (len > sizeof run->bytes) return NULL;
    run->reserved_kind = kind;
    run->reserved_bytes = len;
    return run->bytes;
}

static void direct_commit(ev_out *out) {
    vp_direct_run *run = out->host;
    run->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    const vp_direct_run *run = out->host;
    *bytes = run->with_scratch ? (uint32_t)sizeof scratch : 0u;
    if (!run->with_scratch) return NULL;
    memset(scratch, 0, sizeof scratch);
    return scratch;
}

const vp_direct_run *vp_direct(const vp_direct_input *input) {
    static vp_direct_run run;
    const ev_view_read reads[1] = {{.state = input->menu, .bytes = sizeof empty_menu}};
    ev_view view = {.reads = reads, .read_count = input->menu == NULL ? 0u : 1u, .tail = input->tail,
                    .tail_bytes = input->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = &run, .scratch = direct_scratch};
    ev_head head = {.len = (uint32_t)sizeof(pos_answered_products) + input->tail_bytes, .kind = POS_ANSWERED_PRODUCTS,
                    .seq = 1, .time_us = 1};
    unsigned char payload[sizeof(pos_answered_products)];
    memcpy(payload, input->answered, sizeof payload);
    memset(&run, 0, sizeof run);
    run.with_scratch = input->with_scratch;
    view_products_module.handlers[0].handle(&view, &head, payload, &out);
    return &run;
}
