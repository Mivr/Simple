#include <string.h>

#include "systems/club/reservations/resvtool/src/resvtool_internal.h"

enum { GET_ARGS = 1, UPDATE_ARGS = 5, CANCEL_ARGS = 2 };

static const char *const k_get_args[GET_ARGS] = {"reservation_id"};
static const char *const k_update_args[UPDATE_ARGS] = {"reservation_id", "table", "party_size", "arrival", "notes"};
static const char *const k_cancel_args[CANCEL_ARGS] = {"reservation_id", "reason"};

typedef struct {
    resvtool_text_arg_t table;
    resvtool_number_arg_t party;
    resvtool_number_arg_t arrival;
    resvtool_text_arg_t notes;
} update_args_t;

static void start_ask(resvtool_ask_t *ask, uint8_t kind, const uint8_t id[CLUB_ID_BYTES]) {
    memset(ask, 0, sizeof *ask);
    ask->request.kind = kind;
    memcpy(ask->request.resv, id, CLUB_ID_BYTES);
}

bool resvtool_get_reservation(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    resvtool_run_t run;
    uint8_t id[CLUB_ID_BYTES];
    if (!resvtool_start(ctx, text, is_error, &run)) return resvtool_finish(&run);
    if (resvtool_args_known(&run, args, k_get_args, GET_ARGS) && resvtool_arg_reservation(&run, args, id)) {
        resvtool_put_block(&run, id);
    }
    return resvtool_finish(&run);
}

static bool something_given(const resvtool_run_t *run, const update_args_t *got) {
    if (got->table.given || got->party.given || got->arrival.given || got->notes.given) return true;
    resvtool_fail(run, "give at least one of table, party_size, arrival, notes");
    return false;
}

static bool update_args(const resvtool_run_t *run, const json_value_t *args, uint8_t id[CLUB_ID_BYTES],
                        update_args_t *got) {
    return resvtool_args_known(run, args, k_update_args, UPDATE_ARGS) && resvtool_arg_reservation(run, args, id) &&
           resvtool_arg_text(run, args, &resvtool_table_rule, false, &got->table) &&
           resvtool_arg_party(run, args, false, &got->party) &&
           resvtool_arg_arrival(run, args, false, &got->arrival) &&
           resvtool_arg_text(run, args, &resvtool_notes_rule, false, &got->notes) && something_given(run, got);
}

static void fill_update(resvtool_ask_t *ask, const update_args_t *got) {
    resv_request_t *request = &ask->request;
    if (got->table.given) {
        request->fields |= RESV_F_TABLE;
        memcpy(request->table, got->table.value.ptr, got->table.value.len);
    }
    if (got->party.given) {
        request->fields |= RESV_F_PARTY;
        request->party = (uint8_t)got->party.value;
    }
    if (got->arrival.given) {
        request->fields |= RESV_F_ARRIVAL;
        request->arrival_min = (uint16_t)got->arrival.value;
    }
    if (got->notes.given) {
        request->fields |= RESV_F_NOTES;
        if (got->notes.value.len > 0) request->texts |= RESV_T_NOTES;
        ask->text[RESV_TEXT_NOTES - 1] = got->notes.value;
    }
}

bool resvtool_update_reservation(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    resvtool_run_t run;
    resvtool_ask_t ask;
    update_args_t got;
    uint8_t id[CLUB_ID_BYTES];
    if (!resvtool_start(ctx, text, is_error, &run)) return resvtool_finish(&run);
    if (!update_args(&run, args, id, &got)) return resvtool_finish(&run);
    if (!resvtool_values_allowed(&run, &got.party, &got.arrival)) {
        resvtool_put_block(&run, id);
        return resvtool_finish(&run);
    }
    start_ask(&ask, RESV_UPDATE, id);
    fill_update(&ask, &got);
    resvtool_ask_and_answer(&run, &ask);
    return resvtool_finish(&run);
}

bool resvtool_cancel_reservation(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    resvtool_run_t run;
    resvtool_ask_t ask;
    resvtool_text_arg_t reason;
    uint8_t id[CLUB_ID_BYTES];
    if (!resvtool_start(ctx, text, is_error, &run)) return resvtool_finish(&run);
    if (!resvtool_args_known(&run, args, k_cancel_args, CANCEL_ARGS) || !resvtool_arg_reservation(&run, args, id) ||
        !resvtool_arg_text(&run, args, &resvtool_reason_rule, true, &reason)) {
        return resvtool_finish(&run);
    }
    start_ask(&ask, RESV_CANCEL, id);
    ask.request.fields = RESV_F_STATUS;
    ask.request.texts = RESV_T_REASON;
    ask.text[RESV_TEXT_REASON - 1] = reason.value;
    resvtool_ask_and_answer(&run, &ask);
    return resvtool_finish(&run);
}

bool resvtool_reinstate_reservation(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    resvtool_run_t run;
    resvtool_ask_t ask;
    uint8_t id[CLUB_ID_BYTES];
    if (!resvtool_start(ctx, text, is_error, &run)) return resvtool_finish(&run);
    if (!resvtool_args_known(&run, args, k_get_args, GET_ARGS) || !resvtool_arg_reservation(&run, args, id)) {
        return resvtool_finish(&run);
    }
    start_ask(&ask, RESV_REINSTATE, id);
    ask.request.fields = RESV_F_STATUS;
    resvtool_ask_and_answer(&run, &ask);
    return resvtool_finish(&run);
}
