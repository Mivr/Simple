#include "systems/club/pos/postool/tests/ptfx.h"

#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/base/hub/hub.h"

enum { LOG_CAP = 8192, SIGNALS_CAP = 8, MEM_BYTES = 131072, ARGS_ARENA = 65536, PUT_FACTS = 16 };

static hub_t ptfx_hub;
static _Alignas(64) unsigned char ptfx_mem[MEM_BYTES];
static ev_t ptfx_log_facts[LOG_CAP], ptfx_log_signals[SIGNALS_CAP];
static hub_memlog_t ptfx_log;
static hub_sink_t ptfx_hub_sink;
static club_sink_t ptfx_sink;
static club_call_t ptfx_who;
static club_env_t ptfx_env;
static postool_ctx_t ptfx_ctx;
static char ptfx_text_mem[PTFX_TEXT_CAP];
static core_buf_t ptfx_text_buf;
static bool ptfx_is_error;
static bool ptfx_args_parsed;
static _Alignas(64) unsigned char ptfx_args_mem[ARGS_ARENA];
static uint8_t ptfx_reject_reason;
static uint32_t ptfx_reject_other;
static size_t ptfx_failed_commands;
static const club_module_t *const ptfx_modules[] = {&catalog_module};

static void copy_text(char *field, size_t bytes, const char *text) {
    size_t length = strlen(text);
    memset(field, 0, bytes);
    memcpy(field, text, length < bytes ? length : bytes);
}

static ev_t ptfx_command_facts[PUT_FACTS];

static void command(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    size_t count = 0;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, pos_type(type), payload, bytes)) {
        ptfx_failed_commands++;
        return;
    }
    if (ptfx_sink.submit(ptfx_sink.ctx, &event, ptfx_command_facts, PUT_FACTS, &count) != CLUB_SUBMIT_OK) ptfx_failed_commands++;
}

size_t ptfx_failures(void) {
    return ptfx_failed_commands;
}

static const void *hidden_slice(void *ctx, uint8_t slice) {
    (void)ctx;
    (void)slice;
    return NULL;
}

static club_submit_rc_t fake_submit(void *ctx, const ev_t *cmd, ev_t *facts, size_t cap, size_t *n_facts) {
    ptfx_sink_t kind = (ptfx_sink_t)(uintptr_t)ctx;
    pos_rejected_t rejected;
    *n_facts = 0;
    if (kind == PTFX_SINK_FAILS) return CLUB_SUBMIT_FAILED;
    if (kind == PTFX_SINK_SILENT || cap == 0) return CLUB_SUBMIT_OK;
    memset(&rejected, 0, sizeof rejected);
    rejected.command = cmd->h.type;
    rejected.reason = ptfx_reject_reason;
    rejected.other = ptfx_reject_other;
    if (!ev_put(&facts[0], pos_type(POS_REJECTED), &rejected, sizeof rejected)) return CLUB_SUBMIT_FAILED;
    *n_facts = 1;
    return CLUB_SUBMIT_OK;
}

static bool bind_env(void) {
    return postool_toolset.bind(&ptfx_ctx, &ptfx_env);
}

bool ptfx_open(void) {
    ptfx_failed_commands = 0;
    ptfx_log = (hub_memlog_t){ptfx_log_facts, LOG_CAP, 0, ptfx_log_signals, SIGNALS_CAP, 0, 0};
    ptfx_hub_sink = (hub_sink_t){&ptfx_hub, hub_memlog_out(&ptfx_log)};
    ptfx_sink = hub_sink(&ptfx_hub_sink);
    ptfx_who = (club_call_t){7, 1767225600};
    ptfx_env = (club_env_t){hub_slices(&ptfx_hub), ptfx_sink, &ptfx_who};
    if (hub_open(&ptfx_hub, ptfx_modules, 1, ptfx_mem, sizeof ptfx_mem, NULL) != HUB_OK) return false;
    return bind_env();
}

void ptfx_use_sink(ptfx_sink_t sink, uint8_t reason, uint32_t other) {
    ptfx_reject_reason = reason;
    ptfx_reject_other = other;
    ptfx_env.sink = sink == PTFX_SINK_HUB ? ptfx_sink : (club_sink_t){(void *)(uintptr_t)sink, fake_submit};
    (void)bind_env();
}

void ptfx_hide_catalog(void) {
    ptfx_env.slices.slice = hidden_slice;
    (void)bind_env();
}

void ptfx_group(uint32_t group, const char *name) {
    pos_group_t put;
    memset(&put, 0, sizeof put);
    put.group = group;
    copy_text(put.name, sizeof put.name, name);
    if (strlen(name) > sizeof put.name) put.flags = POS_FLAG_NAME_CUT;
    command(POS_PUT_GROUP, &put, sizeof put);
}

pos_put_item_t ptfx_put_of(uint32_t pos_id, int32_t price_cents, uint32_t group) {
    pos_put_item_t put;
    memset(&put, 0, sizeof put);
    put.pos_id = pos_id;
    put.prev_pos_id = pos_id;
    put.price_cents = price_cents;
    put.tax_group = PTFX_TAX;
    put.unit = PTFX_UNIT;
    put.groups[0] = group;
    put.n_groups = group == 0 ? 0 : 1;
    put.inv[0] = 'P';
    put.inv[1] = (char)('0' + pos_id / 1000 % 10);
    put.inv[2] = (char)('0' + pos_id / 100 % 10);
    put.inv[3] = (char)('0' + pos_id / 10 % 10);
    put.inv[4] = (char)('0' + pos_id % 10);
    return put;
}

void ptfx_put(const pos_put_item_t *put, const char *name) {
    pos_put_name_t named;
    memset(&named, 0, sizeof named);
    named.pos_id = put->pos_id;
    copy_text(named.name, sizeof named.name, name);
    if (strlen(name) > sizeof named.name) named.flags = POS_FLAG_NAME_CUT;
    command(POS_PUT_ITEM, put, sizeof *put);
    command(POS_PUT_ITEM_NAME, &named, sizeof named);
}

void ptfx_item(uint32_t pos_id, int32_t price_cents, uint32_t group, const char *name) {
    pos_put_item_t put = ptfx_put_of(pos_id, price_cents, group);
    ptfx_put(&put, name);
}

void ptfx_pull_complete(uint32_t last_pos_id, uint32_t count) {
    pos_pull_complete_t done = {last_pos_id, count};
    command(POS_PULL_COMPLETE, &done, sizeof done);
}

void ptfx_done(uint32_t change, uint32_t rev, uint32_t pos_id) {
    pos_change_done_t done = {change, rev, pos_id, 0};
    command(POS_CHANGE_DONE, &done, sizeof done);
}

void ptfx_refused(uint32_t change, uint32_t rev, const char *reason) {
    pos_failure_t failure;
    memset(&failure, 0, sizeof failure);
    failure.change = change;
    failure.rev = rev;
    copy_text(failure.reason, sizeof failure.reason, reason);
    command(POS_CHANGE_REFUSED, &failure, sizeof failure);
}

pos_put_category_t ptfx_category_of(uint32_t group, uint32_t prev_group, int32_t order) {
    pos_put_category_t put;
    memset(&put, 0, sizeof put);
    put.group = group;
    put.prev_group = prev_group;
    put.order = order;
    return put;
}

void ptfx_category_name(uint32_t group, const char *name) {
    pos_group_t put;
    memset(&put, 0, sizeof put);
    put.group = group;
    copy_text(put.name, sizeof put.name, name);
    if (strlen(name) > sizeof put.name) put.flags = POS_FLAG_NAME_CUT;
    command(POS_PUT_CATEGORY_NAME, &put, sizeof put);
}

void ptfx_put_category(const pos_put_category_t *put) {
    command(POS_PUT_CATEGORY, put, sizeof *put);
}

void ptfx_category(uint32_t group, uint32_t prev_group, int32_t order, const char *name) {
    pos_put_category_t put = ptfx_category_of(group, prev_group, order);
    ptfx_category_name(group, name);
    ptfx_put_category(&put);
}

void ptfx_categories_complete(uint32_t last_group, uint32_t count) {
    pos_categories_complete_t done = {last_group, count};
    command(POS_CATEGORIES_COMPLETE, &done, sizeof done);
}

void ptfx_category_done(uint32_t change, uint32_t rev, uint32_t group) {
    pos_category_done_t done = {change, rev, group, 0};
    command(POS_CATEGORY_DONE, &done, sizeof done);
}

void ptfx_category_refused(uint32_t change, uint32_t rev, const char *reason) {
    pos_failure_t failure;
    memset(&failure, 0, sizeof failure);
    failure.change = change;
    failure.rev = rev;
    copy_text(failure.reason, sizeof failure.reason, reason);
    command(POS_CATEGORY_REFUSED, &failure, sizeof failure);
}

void ptfx_list_menu(void) {
    pos_put_category_t door = ptfx_category_of(PTFX_DOOR, PTFX_SOFT, 7);
    door.stand = PTFX_STAND;
    door.flags = POS_CATEGORY_FLAG_EXTRAS;
    copy_text(door.stand_name, sizeof door.stand_name, "Door printer");
    ptfx_category(PTFX_COCKTAILS, 0, 3, "Cocktails");
    ptfx_category(PTFX_HOT, PTFX_COCKTAILS, 4, "Hot drinks");
    ptfx_category(PTFX_SOFT, PTFX_HOT, 5, "Soft drinks");
    ptfx_category_name(PTFX_DOOR, "Вход");
    ptfx_put_category(&door);
    ptfx_category(PTFX_SPECIALS, PTFX_DOOR, 9, "Specials");
    ptfx_categories_complete(PTFX_SPECIALS, 5);
}

void ptfx_menu(void) {
    pos_put_item_t retired = ptfx_put_of(31, 250, PTFX_SOFT);
    retired.forbid = 1;
    ptfx_group(PTFX_COCKTAILS, "Cocktails");
    ptfx_group(PTFX_HOT, "Hot drinks");
    ptfx_group(PTFX_SOFT, "Soft drinks");
    ptfx_group(PTFX_DOOR, "Вход");
    ptfx_group(PTFX_SPECIALS, "Specials");
    ptfx_item(17, 650, PTFX_COCKTAILS, "Gin tonic");
    ptfx_item(18, 700, PTFX_COCKTAILS, "Mojito");
    ptfx_item(22, 200, PTFX_HOT, "Espresso");
    ptfx_item(23, 280, PTFX_HOT, "Cappuccino");
    ptfx_item(30, 400, PTFX_SOFT, "Лимонада");
    ptfx_put(&retired, "Айрян");
    ptfx_item(40, 1000, PTFX_DOOR, "Вход вечер");
}

static const json_value_t *parse_args(core_arena_t *arena, const char *args, bool *ok) {
    const json_value_t *root = NULL;
    *ok = true;
    if (args == NULL) return NULL;
    *ok = json_parse(arena, core_str_from_cstr(args), NULL, &root, NULL) == JSON_OK;
    return root;
}

bool ptfx_call_with_text(unsigned tool, const char *args, size_t text_cap) {
    core_arena_t arena;
    const json_value_t *root;
    bool parsed;
    if (tool >= postool_toolset.n_tools || text_cap > sizeof ptfx_text_mem) return false;
    if (!core_arena_init(&arena, ptfx_args_mem, sizeof ptfx_args_mem)) return false;
    root = parse_args(&arena, args, &parsed);
    ptfx_args_parsed = parsed;
    if (!parsed || !core_buf_init(&ptfx_text_buf, ptfx_text_mem, text_cap)) return false;
    ptfx_is_error = false;
    return postool_toolset.tools[tool].call(&ptfx_ctx, root, &ptfx_text_buf, &ptfx_is_error);
}

bool ptfx_call(unsigned tool, const char *args) {
    return ptfx_call_with_text(tool, args, sizeof ptfx_text_mem);
}

const char *ptfx_text(void) {
    return core_buf_cstr(&ptfx_text_buf);
}

bool ptfx_parsed(void) {
    return ptfx_args_parsed;
}

bool ptfx_error(void) {
    return ptfx_is_error;
}

const pos_slice_t *ptfx_catalog(void) {
    return hub_slice(&ptfx_hub, CLUB_SLICE_POS);
}

size_t ptfx_logged(void) {
    return ptfx_log.n_facts;
}

uint16_t ptfx_fact_type(size_t index) {
    return index < ptfx_log.n_facts ? ptfx_log_facts[index].h.type : 0;
}

pos_change_set_t ptfx_change_set(size_t index) {
    pos_change_set_t change;
    memset(&change, 0xFF, sizeof change);
    if (index < ptfx_log.n_facts) (void)ev_get(&ptfx_log_facts[index], pos_type(POS_CHANGE_SET), &change, sizeof change);
    return change;
}

pos_rejected_t ptfx_rejected(size_t index) {
    pos_rejected_t rejected;
    memset(&rejected, 0xFF, sizeof rejected);
    if (index < ptfx_log.n_facts) (void)ev_get(&ptfx_log_facts[index], pos_type(POS_REJECTED), &rejected, sizeof rejected);
    return rejected;
}

uint32_t ptfx_key(uint32_t pos_id) {
    return pos_key_of_pos_id(ptfx_catalog(), pos_id);
}
