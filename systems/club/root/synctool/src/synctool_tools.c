#include <string.h>

#include "systems/club/root/synctool/src/synctool_impl.h"

static const char not_available[] = "Failed: the sync status is not available.";

typedef struct {
    bool named;
    core_str_t system;
    const club_adapter_t *chosen[SYNCTOOL_ADAPTERS_MAX];
    size_t n_chosen;
} synctool_pick_t;

static bool is_bound(const synctool_ctx_t *c) {
    return c != NULL && c->bound;
}

static void put_count_line(core_buf_t *text, size_t n) {
    if (n == 0) {
        synctool_put(text, "No outside systems are connected.\n");
        return;
    }
    core_buf_put_u64(text, n);
    synctool_put(text, n == 1 ? " outside system.\n" : " outside systems.\n");
}

static void show_status(const synctool_ctx_t *c, const json_value_t *args, core_buf_t *text, bool *is_error) {
    size_t i;
    if (json_len(args) > 0) {
        synctool_put_bad_argument(text, is_error, json_key_at(args, 0), ": get_sync_status takes no arguments.");
        return;
    }
    if (!is_bound(c)) {
        synctool_put_error(text, is_error, not_available);
        return;
    }
    put_count_line(text, c->n_adapters);
    for (i = 0; i < c->n_adapters; i++) synctool_put_status_line(text, &c->env, c->adapters[i]);
}

bool synctool_get_sync_status(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    if (text == NULL || is_error == NULL || !synctool_arguments_are_an_object(args)) return false;
    *is_error = false;
    show_status(ctx, args, text, is_error);
    return !core_buf_overflow(text);
}

static bool read_arguments(const json_value_t *args, synctool_pick_t *pick, core_buf_t *text, bool *is_error) {
    size_t i;
    for (i = 0; i < json_len(args); i++) {
        core_str_t key = json_key_at(args, i);
        if (!core_str_eq(key, core_str_from_cstr("system"))) {
            synctool_put_bad_argument(text, is_error, key, ": sync_now takes only system.");
            return false;
        }
        if (!json_get_str(json_at(args, i), &pick->system)) {
            synctool_put_bad_argument(text, is_error, key, ": it must be a string.");
            return false;
        }
        pick->named = true;
    }
    return true;
}

static void put_names(core_buf_t *text, const club_adapter_t *const *adapters, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        if (i > 0) synctool_put(text, ", ");
        synctool_put(text, adapters[i]->name);
    }
}

static void put_unknown_system(const synctool_ctx_t *c, core_str_t system, core_buf_t *text, bool *is_error) {
    synctool_put(text, "Bad argument system: no outside system is named \"");
    synctool_put_echo(text, system);
    synctool_put(text, "\"; the names are ");
    put_names(text, c->adapters, c->n_adapters);
    synctool_put_error(text, is_error, ".");
}

static bool choose(const synctool_ctx_t *c, synctool_pick_t *pick, core_buf_t *text, bool *is_error) {
    size_t i;
    if (c->n_adapters == 0) {
        synctool_put_error(text, is_error, "Refused: no outside systems are connected.");
        return false;
    }
    for (i = 0; i < c->n_adapters; i++) {
        const club_adapter_t *a = c->adapters[i];
        if (!pick->named || synctool_same_name(a->name, pick->system)) pick->chosen[pick->n_chosen++] = a;
    }
    if (pick->n_chosen > 0) return true;
    put_unknown_system(c, pick->system, text, is_error);
    return false;
}

static const ev_type_t *sync_now_row(void) {
    size_t i;
    for (i = 0; i < club_root_n_types; i++) {
        if (club_root_types[i].id == CLUB_SYNC_NOW) return &club_root_types[i];
    }
    return NULL;
}

static bool request_one(const synctool_ctx_t *c, const club_adapter_t *adapter) {
    club_sync_now_t payload;
    ev_t command;
    ev_t facts[SYNCTOOL_FACTS_CAP];
    size_t n_facts = 0;
    memset(&payload, 0, sizeof payload);
    memset(&command, 0, sizeof command);
    payload.adapter = adapter->id;
    if (!ev_put(&command, sync_now_row(), &payload, sizeof payload)) return false;
    return club_submit(&c->env, &command, facts, SYNCTOOL_FACTS_CAP, &n_facts) == CLUB_SUBMIT_OK;
}

static bool request_all(const synctool_ctx_t *c, const synctool_pick_t *pick, core_buf_t *text, bool *is_error) {
    size_t i;
    for (i = 0; i < pick->n_chosen; i++) {
        if (request_one(c, pick->chosen[i])) continue;
        synctool_put(text, "Failed: the sync request for ");
        synctool_put(text, pick->chosen[i]->name);
        synctool_put_error(text, is_error, " could not be recorded; nothing more was requested.");
        return false;
    }
    return true;
}

static void put_requested(const synctool_ctx_t *c, const synctool_pick_t *pick, core_buf_t *text) {
    size_t i;
    synctool_put(text, "Requested a sync of ");
    put_names(text, pick->chosen, pick->n_chosen);
    synctool_put(text, "; it runs in the background.\n");
    for (i = 0; i < pick->n_chosen; i++) synctool_put_status_line(text, &c->env, pick->chosen[i]);
}

static void sync_chosen(const synctool_ctx_t *c, const json_value_t *args, core_buf_t *text, bool *is_error) {
    synctool_pick_t pick;
    memset(&pick, 0, sizeof pick);
    if (!read_arguments(args, &pick, text, is_error)) return;
    if (!is_bound(c)) {
        synctool_put_error(text, is_error, not_available);
        return;
    }
    if (!choose(c, &pick, text, is_error) || !request_all(c, &pick, text, is_error)) return;
    put_requested(c, &pick, text);
}

bool synctool_sync_now(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    if (text == NULL || is_error == NULL || !synctool_arguments_are_an_object(args)) return false;
    *is_error = false;
    sync_chosen(ctx, args, text, is_error);
    return !core_buf_overflow(text);
}
