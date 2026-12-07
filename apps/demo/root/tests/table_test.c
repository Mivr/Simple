#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/root/tests/kit.h"
#include "ctest/ctest.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/foreign/tally_foreign.h"

enum { ROWS = 14, STATE_ROWS = 5, SETUP = 6 };

typedef struct table_row {
    const char *action;
    const char *arguments;
    const char *text;
} table_row;

static const table_row setup[SETUP] = {
    {"add", "\"counter\":3,\"amount\":7", "Counter 3 is now 7 (changed by 7).\n"},
    {"add", "\"counter\":5,\"amount\":1000", "Counter 5 is now 1000 (changed by 1000).\n"},
    {"add", "\"counter\":5,\"amount\":1000", "Counter 5 is now 2000 (changed by 1000).\n"},
    {"add", "\"counter\":5,\"amount\":1000", "Counter 5 is now 3000 (changed by 1000).\n"},
    {"add", "\"counter\":5,\"amount\":1000", "Counter 5 is now 4000 (changed by 1000).\n"},
    {"add", "\"counter\":5,\"amount\":500", "Counter 5 is now 4500 (changed by 500).\n"},
};

static const table_row rows[ROWS] = {
    {"add", "\"counter\":3,\"amount\":5", "Counter 3 is now 12 (changed by 5).\n"},
    {"add", "\"counter\":3,\"amount\":-20", "Counter 3 is now -8 (changed by -20).\n"},
    {"show", "\"counter\":3", "Counter 3 is -8.\n"},
    {"show", "\"counter\":64", "Counter 64 is 0.\n"},
    {"add", "\"counter\":5,\"amount\":1000", "Refused: counter 5 is 4500; adding 1000 would leave -5000 to 5000.\n"},
    {"add", "", "counter is required"},
    {"add", "\"counter\":3", "amount is required"},
    {"add", "\"counter\":0,\"amount\":1", "counter must be an integer from 1 to 64"},
    {"add", "\"counter\":\"3\",\"amount\":1", "counter must be an integer from 1 to 64"},
    {"add", "\"counter\":3,\"amount\":1001", "amount must be an integer from -1000 to 1000"},
    {"add", "\"counter\":3,\"amount\":1,\"x\":1", "unknown argument; the arguments are counter and amount"},
    {"show", "", "counter is required"},
    {"show", "\"counter\":65", "counter must be an integer from 1 to 64"},
    {"show", "\"amount\":1", "unknown argument; the argument is counter"},
};

static bool served(const table_row *row) {
    uint32_t client = kit_tool(hostsim_now(&kit_sim), row->action, row->arguments);
    return client != 0 && kit_quiet() && kit_tool_answered(client, row->action, row->arguments, row->text);
}

static void serve_rows(ctest_t *test, const table_row *list, uint32_t from, uint32_t last) {
    for (uint32_t index = from; index < last; index++) CHECK(test, served(&list[index]));
}

static void t_every_row_of_5_6s_table_is_served(ctest_t *test) {
    CHECK(test, kit_serving(&demo_root_config));
    serve_rows(test, setup, 0, SETUP);
    serve_rows(test, rows, 0, STATE_ROWS);
    CHECK_EQ_I64(test, kit_total(3), -8);
    CHECK_EQ_I64(test, kit_total(5), 4500);
    CHECK(test, kit_stopped());
    CHECK(test, kit_replays_same());
    CHECK(test, kit_serving(&demo_root_config));
    serve_rows(test, rows, STATE_ROWS, ROWS);
    CHECK_EQ_I64(test, kit_total(3), 0);
    CHECK(test, kit_stopped());
    CHECK(test, kit_replays_same());
}

CTEST_SUITE("table", {"every_row_of_5_6s_table_is_served", t_every_row_of_5_6s_table_is_served})
