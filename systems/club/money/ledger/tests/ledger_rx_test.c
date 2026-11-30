#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/elog/elog.h"
#include "lib/rt/rx/rx.h"
#include "lib/rt/rxindex/rxindex.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/money/ledger/tests/lgfx.h"

enum {
    NIGHT = LGFX_NIGHT,
    SLICES = LEDGER_TEXTS_SLICE + 1,
    QUEUE = 64,
    LOG = 1024,
    INDEX_WORDS = 4096,
    HUB_MEMORY = 1572864,
    HUB_FACTS = 8
};

typedef struct {
    rx_t runtime;
    lgfx_store_t store;
    uint64_t unused[SLICES];
    rx_slice_t slices[SLICES];
    ev_t queue[QUEUE];
    ev_t log[LOG];
    uint64_t index[INDEX_WORDS];
} runtime_t;

static rx_wiring_t g_wiring;
static runtime_t g_live, g_replay;
static rx_effects_t g_effects;
static hub_t g_hub;
static _Alignas(64) unsigned char g_hub_memory[HUB_MEMORY];
static ev_t g_hub_facts[HUB_FACTS];
static const club_module_t *const g_modules[] = {&ledger_module};

static bool start(runtime_t *run) {
    rx_config_t config;
    uint8_t slot;
    g_wiring = lgfx_wiring();
    lgfx_reset(&run->store);
    for (slot = 0; slot < SLICES; slot++) {
        run->slices[slot] = (rx_slice_t){&run->unused[slot], sizeof run->unused[slot]};
    }
    run->slices[LEDGER_SLICE] = (rx_slice_t){&run->store.ledger, sizeof run->store.ledger};
    run->slices[LEDGER_TEXTS_SLICE] = (rx_slice_t){&run->store.texts, sizeof run->store.texts};
    if (rxwire_index_bytes(&g_wiring) > sizeof run->index) return false;
    config = (rx_config_t){&g_wiring, run->slices, SLICES, run->queue, QUEUE, run->log, LOG,
                           run->index, sizeof run->index, NULL, 0, RX_VERSIONS_BY_CALL};
    return rx_init(&run->runtime, &config);
}

static unsigned push_and_run(uint16_t type, const void *payload, size_t bytes) {
    ev_t command = lgfx_ev(type, payload, bytes);
    unsigned facts = 0;
    if (!rx_push(&g_live.runtime, &command)) return 1000;
    while (rx_step(&g_live.runtime, &g_effects)) {
        if (g_effects.flags != 0) return 1000;
        facts += g_effects.n;
    }
    return facts;
}

static unsigned add_cash(uint8_t direction, int32_t amount_cents, int32_t night) {
    ledger_entry_t entry = lgfx_entry(direction, amount_cents, night);
    entry.note_len = 12;
    return push_and_run(LEDGER_ADD_ENTRY, &entry, sizeof entry);
}

static unsigned put_note(uint32_t entry, const char *note) {
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    textparts_part_t part;
    lgfx_owner_id(owner, entry);
    part = lgfx_part(owner, LEDGER_TEXT_ENTRY_NOTE, note, 0);
    return push_and_run(LEDGER_PUT_TEXT, &part, sizeof part);
}

static unsigned record(int32_t night, int32_t counted_cents) {
    ledger_count_t count = lgfx_count(night, counted_cents, true);
    return push_and_run(LEDGER_RECORD_COUNT, &count, sizeof count);
}

static unsigned import_row(uint32_t import_key) {
    ledger_entry_t entry = lgfx_imported(LEDGER_OUT, 900, NIGHT - 1, import_key);
    return push_and_run(LEDGER_PUT_IMPORTED_ENTRY, &entry, sizeof entry);
}

static void t_commands_through_rx_give_logged_facts_and_the_expected_book(ctest_t *t) {
    ledger_void_t voiding = lgfx_voiding(2, "typo");
    CHECK(t, start(&g_live));
    CHECK_EQ_U64(t, import_row(1), 1);
    CHECK_EQ_U64(t, add_cash(LEDGER_IN, 39500, NIGHT), 1);
    CHECK_EQ_U64(t, put_note(2, "bar takings"), 1);
    CHECK_EQ_U64(t, put_note(2, "bar takings."), 1);
    CHECK_EQ_U64(t, record(NIGHT, 38000), 2);
    CHECK_EQ_U64(t, push_and_run(LEDGER_VOID_ENTRY, &voiding, sizeof voiding), 1);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.runtime)), 7);
    CHECK_EQ_I64(t, ledger_balance(&g_live.store.ledger), 38000);
    CHECK_EQ_U64(t, g_live.store.ledger.n_rejected, 2);
    CHECK_EQ_STR(t, lgfx_order(&g_live.store.ledger), "e1 e2 c1 e3");
}

static void t_an_identical_import_appends_nothing(ctest_t *t) {
    CHECK(t, start(&g_live));
    CHECK_EQ_U64(t, import_row(1), 1);
    CHECK_EQ_U64(t, import_row(1), 0);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.runtime)), 1);
}

static unsigned replay_into_a_fresh_runtime(void) {
    elog_it_t cursor;
    const ev_t *event;
    unsigned replayed = 0;
    if (!start(&g_replay)) return 0;
    if (!elog_since(rx_log(&g_live.runtime), elog_oldest(rx_log(&g_live.runtime)), &cursor)) return 0;
    while ((event = elog_next(&cursor)) != NULL) {
        if (!rx_push(&g_replay.runtime, event) || !rx_step(&g_replay.runtime, &g_effects) || g_effects.n != 0) return 0;
        replayed++;
    }
    return replayed;
}

static void t_replaying_the_rx_log_rebuilds_both_slices(ctest_t *t) {
    ledger_void_t voiding = lgfx_voiding(1, "typo");
    CHECK(t, start(&g_live));
    CHECK_EQ_U64(t, import_row(1), 1);
    CHECK_EQ_U64(t, add_cash(LEDGER_IN, 39500, NIGHT), 1);
    CHECK_EQ_U64(t, put_note(2, "bar takings."), 1);
    CHECK_EQ_U64(t, record(NIGHT, 38000), 2);
    CHECK_EQ_U64(t, push_and_run(LEDGER_VOID_ENTRY, &voiding, sizeof voiding), 1);
    CHECK_EQ_U64(t, replay_into_a_fresh_runtime(), elog_len(rx_log(&g_live.runtime)));
    CHECK_EQ_MEM(t, &g_replay.store.ledger, sizeof g_replay.store.ledger, &g_live.store.ledger,
                 sizeof g_live.store.ledger);
    CHECK_EQ_MEM(t, &g_replay.store.texts, sizeof g_replay.store.texts, &g_live.store.texts,
                 sizeof g_live.store.texts);
}

static void t_the_module_validates_in_the_hub_and_answers_a_command(ctest_t *t) {
    hub_memlog_t log = {g_hub_facts, HUB_FACTS, 0, NULL, 0, 0, 0};
    hub_out_t out = hub_memlog_out(&log);
    hub_report_t report;
    hub_ran_t ran;
    ledger_entry_t entry = lgfx_entry(LEDGER_IN, 1000, NIGHT);
    ev_t command = lgfx_ev(LEDGER_ADD_ENTRY, &entry, sizeof entry);
    CHECK(t, hub_memory_bytes(g_modules, 1) <= sizeof g_hub_memory);
    CHECK_EQ_U64(t, hub_open(&g_hub, g_modules, 1, g_hub_memory, sizeof g_hub_memory, &report), HUB_OK);
    CHECK_EQ_U64(t, hub_run(&g_hub, &command, &out, &ran), HUB_OK);
    CHECK_EQ_U64(t, log.n_facts, 1);
    CHECK_EQ_U64(t, g_hub_facts[0].h.type, LEDGER_ENTRY_ADDED);
    CHECK_EQ_I64(t, ledger_balance(hub_slice(&g_hub, LEDGER_SLICE)), 1000);
    CHECK(t, lgfx_str_is(ledger_counterparty(hub_slice(&g_hub, LEDGER_TEXTS_SLICE), 1), "Lemon Stall"));
}

CTEST_SUITE("ledger_rx",
    {"commands_through_rx_give_logged_facts_and_the_expected_book",
     t_commands_through_rx_give_logged_facts_and_the_expected_book},
    {"an_identical_import_appends_nothing", t_an_identical_import_appends_nothing},
    {"replaying_the_rx_log_rebuilds_both_slices", t_replaying_the_rx_log_rebuilds_both_slices},
    {"the_module_validates_in_the_hub_and_answers_a_command", t_the_module_validates_in_the_hub_and_answers_a_command})
