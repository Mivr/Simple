#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/appfx.h"

enum { FAMILY_COUNT = 15, DESCRIPTION_MAX = 2048, LIST_BODY_MAX = 65536, JOINED_MAX = 512 };

typedef enum {
    HINTS_READ_ONLY = 0,
    HINTS_WRITE,
    HINTS_IDEMPOTENT,
    HINTS_DESTRUCTIVE,
    HINTS_DESTRUCTIVE_IDEMPOTENT
} hints_t;

typedef struct {
    const char *name;
    const char *title;
    const char *actions;
    const char *first_line;
    hints_t hints;
} family_row_t;

static const family_row_t k_families[FAMILY_COUNT] = {
    {"calendar", "Calendar", "upcoming,find,series", "\n- upcoming (list_upcoming_events): ", HINTS_READ_ONLY},
    {"people", "People", "list,add,update,remove", "\n- list (list_people): ", HINTS_DESTRUCTIVE},
    {"sync", "Sync", "status,run", "\n- status (get_sync_status): ", HINTS_IDEMPOTENT},
    {"feedback", "Feedback", "request,report,list,get,comment,edit,withdraw,set_status",
     "\n- request (request_feature): ", HINTS_DESTRUCTIVE},
    {"money", "Money", "get,list,set_forecast", "\n- get (get_night_income): ", HINTS_IDEMPOTENT},
    {"pos", "Point of sale",
     "list_products,list_categories,add_product,update_product,remove_product,restore_product,check_changes,"
     "add_category,update_category,remove_category",
     "\n- list_products (list_products): ", HINTS_DESTRUCTIVE},
    {"reservations", "Table reservations", "list,get,update,cancel,reinstate,book",
     "\n- list (list_reservations): ", HINTS_DESTRUCTIVE},
    {"shifts", "Staff shifts",
     "list,mine,assign,unassign,add,remove,list_defaults,set_defaults,list_positions,set_position",
     "\n- list (list_shifts): ", HINTS_DESTRUCTIVE},
    {"cash", "Cash ledger", "list,balance,summary,counts,add,void,count,book_till", "\n- list (list_cash_ledger): ",
     HINTS_DESTRUCTIVE},
    {"notifications", "Notifications", "list,mark_done", "\n- list (list_notifications): ",
     HINTS_DESTRUCTIVE_IDEMPOTENT},
    {"bank", "Bank", "card_income,wallet,request_payment,list_requests,mark_paid,cancel_request",
     "\n- card_income (get_card_income): ", HINTS_DESTRUCTIVE},
    {"invoices", "Supplier invoices",
     "submit_file,list_files,submit_reading,list,get,correct,link_payment,unlink_payment,mark_not_invoice",
     "\n- submit_file (submit_invoice_file): ", HINTS_DESTRUCTIVE},
    {"books", "Bank books",
     "accounts,set_account,submit_statement,submit_lines,lines,suggest,apply_suggestions,match,unmatch,void",
     "\n- accounts (list_bank_accounts): ", HINTS_DESTRUCTIVE},
    {"monthend", "Month end",
     "status,confirm,devices,set_device,submit_fiscal_report,fiscal,set_supplier_class,pnl,export,close,reopen",
     "\n- status (get_month_status): ", HINTS_DESTRUCTIVE},
    {"labour", "Labour records", "contracts,set_contract,set_role,report,coverage,approve_schedule,export",
     "\n- contracts (list_contracts): ", HINTS_WRITE},
};

static const char k_ana[] = "ana@example.com";

static app_t g_app;
static app_replay_t g_replayed;
static char g_joined[JOINED_MAX];

static bool opened(void) {
    return fx_start() && fx_access_log(&g_app) && app_open(&g_app, fx_fs(), NULL, 0, &g_replayed) == APP_OK;
}

static core_str_t listed(void) {
    app_serve_t kind;
    const char *raw = fx_post("", "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\"}");
    return fx_serve(&g_app, raw, strlen(raw), false, &kind);
}

static const char *joined_enum(const json_value_t *tool) {
    const json_value_t *names = fx_at(fx_at(fx_at(fx_at(tool, "inputSchema"), "properties"), "action"), "enum");
    core_buf_t buffer;
    if (!core_buf_init(&buffer, g_joined, sizeof g_joined)) {
        return "";
    }
    for (size_t index = 0; index < json_len(names); index++) {
        core_str_t name = {NULL, 0};
        if (index > 0) {
            core_buf_put_char(&buffer, ',');
        }
        if (json_get_str(json_at(names, index), &name)) {
            core_buf_put_str(&buffer, name);
        }
    }
    return core_buf_overflow(&buffer) ? "" : core_buf_cstr(&buffer);
}

static bool holds(core_str_t text, const char *needle) {
    size_t length = strlen(needle);
    for (size_t at = 0; length <= text.len && at <= text.len - length; at++) {
        if (memcmp(text.ptr + at, needle, length) == 0) {
            return true;
        }
    }
    return false;
}

static bool hint_is(const json_value_t *tool, const char *hint, bool want) {
    bool value = !want;
    return json_get_bool(fx_at(fx_at(tool, "annotations"), hint), &value) && value == want;
}

static bool hints_are(const json_value_t *tool, hints_t hints) {
    if (hints == HINTS_READ_ONLY) {
        return hint_is(tool, "readOnlyHint", true);
    }
    return hint_is(tool, "readOnlyHint", false) &&
           hint_is(tool, "destructiveHint", hints == HINTS_DESTRUCTIVE || hints == HINTS_DESTRUCTIVE_IDEMPOTENT) &&
           hint_is(tool, "idempotentHint", hints == HINTS_IDEMPOTENT || hints == HINTS_DESTRUCTIVE_IDEMPOTENT);
}

static void check_family(ctest_t *t, const json_value_t *tool, const family_row_t *row) {
    core_str_t description = {NULL, 0};
    const char *actions = joined_enum(tool);
    CHECK(t, fx_str_is(fx_at(tool, "name"), row->name));
    CHECK(t, fx_str_is(fx_at(tool, "title"), row->title));
    CHECK_EQ_STR(t, actions, row->actions);
    CHECK(t, json_get_str(fx_at(tool, "description"), &description));
    CHECK(t, description.len <= DESCRIPTION_MAX);
    CHECK(t, holds(description, row->first_line));
    CHECK(t, hints_are(tool, row->hints));
}

static void t_tools_list_holds_the_fifteen_families_in_order(ctest_t *t) {
    const json_value_t *tools;
    CHECK(t, opened());
    tools = fx_at(fx_at(fx_json_body(listed()), "result"), "tools");
    CHECK_EQ_U64(t, json_len(tools), FAMILY_COUNT);
    for (size_t index = 0; index < FAMILY_COUNT; index++) {
        check_family(t, json_at(tools, index), &k_families[index]);
    }
}

static void t_the_whole_list_stays_small(ctest_t *t) {
    CHECK(t, opened());
    CHECK(t, listed().len < LIST_BODY_MAX);
}

static void expect_refusal_without_writing(ctest_t *t, const char *family, const char *arguments, const char *text) {
    uint64_t before = fx_file_size(app_log_name());
    core_str_t reply = fx_call_as(&g_app, k_ana, family, arguments);
    CHECK(t, fx_tool_error(reply));
    CHECK(t, fx_text_is(reply, text));
    CHECK_EQ_U64(t, fx_file_size(app_log_name()), before);
}

static void t_a_missing_or_unknown_action_names_the_actions(ctest_t *t) {
    CHECK(t, opened());
    expect_refusal_without_writing(t, "people", "{\"name\":\"Ana\"}",
                                   "action: required; give one of list, add, update, remove.");
    expect_refusal_without_writing(t, "sync", "{\"action\":\"now\"}", "action: give one of status, run.");
}

static void t_an_old_tool_name_says_where_it_went(ctest_t *t) {
    CHECK(t, opened());
    expect_refusal_without_writing(t, "list_cash_counts", "{}",
                                   "Unknown tool list_cash_counts: it is now the tool cash with action counts.");
    expect_refusal_without_writing(t, "add_person", "{\"name\":\"Ana\"}",
                                   "Unknown tool add_person: it is now the tool people with action add.");
    expect_refusal_without_writing(t, "list_bank_accounts", "{}",
                                   "Unknown tool list_bank_accounts: it is now the tool books with action accounts.");
    expect_refusal_without_writing(t, "void_bank_entry", "{}",
                                   "Unknown tool void_bank_entry: it is now the tool books with action void.");
    expect_refusal_without_writing(t, "reopen_month", "{}",
                                   "Unknown tool reopen_month: it is now the tool monthend with action reopen.");
    expect_refusal_without_writing(t, "get_labour_report", "{}",
                                   "Unknown tool get_labour_report: it is now the tool labour with action report.");
}

static void t_every_family_answers_one_of_its_read_actions(ctest_t *t) {
    static const char *const calls[][3] = {
        {"calendar", "series", "{}"},
        {"people", "list", "{}"},
        {"sync", "status", "{}"},
        {"feedback", "list", "{}"},
        {"money", "list", "{\"from_date\":\"2027-01-01\",\"to_date\":\"2027-01-02\"}"},
        {"pos", "list_categories", "{}"},
        {"reservations", "list", "{\"date\":\"2027-01-02\"}"},
        {"shifts", "list_positions", "{}"},
        {"cash", "balance", "{}"},
        {"notifications", "list", "{}"},
        {"bank", "list_requests", "{}"},
        {"invoices", "list", "{}"},
        {"books", "accounts", "{}"},
        {"monthend", "devices", "{}"},
        {"labour", "contracts", "{}"},
    };
    CHECK(t, opened());
    for (size_t index = 0; index < sizeof calls / sizeof calls[0]; index++) {
        core_str_t reply = fx_act_as(&g_app, k_ana, calls[index][0], calls[index][1], calls[index][2]);
        CHECK_EQ_U64(t, fx_status(reply), 200);
        CHECK(t, !fx_tool_error(reply));
    }
}

CTEST_SUITE("app_families",
            {"tools_list_holds_the_fifteen_families_in_order", t_tools_list_holds_the_fifteen_families_in_order},
            {"the_whole_list_stays_small", t_the_whole_list_stays_small},
            {"a_missing_or_unknown_action_names_the_actions", t_a_missing_or_unknown_action_names_the_actions},
            {"an_old_tool_name_says_where_it_went", t_an_old_tool_name_says_where_it_went},
            {"every_family_answers_one_of_its_read_actions", t_every_family_answers_one_of_its_read_actions})
