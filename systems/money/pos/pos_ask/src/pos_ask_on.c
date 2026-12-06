#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/pos/pos_ask/src/pos_ask_glue.h"

typedef void (*pos_ask_fn)(const pos_ask_run *run);

static const pos_ask_fn pos_ask_tools[POS_TOOLS] = {
    pos_ask_list_products,   pos_ask_list_categories,    pos_ask_add_product,  pos_ask_update_product,
    pos_ask_remove_product,  pos_ask_restore_product,    pos_ask_get_product_change,
    pos_ask_add_category,    pos_ask_update_category,    pos_ask_remove_category};

static const char pos_ask_internal_failure[] = "the catalog is not available";

typedef struct pos_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} pos_ask_work;

static bool pos_ask_answers_categories(uint16_t tool) {
    return tool == POS_TOOL_LIST_CATEGORIES || (tool >= POS_TOOL_ADD_CATEGORY && tool < POS_TOOLS);
}

static void pos_ask_products_text(const call_request *call, pos_answered_products *answered, core_str_t text,
                                  ev_out *out) {
    unsigned char *tail = NULL;
    answered->call = *call;
    answered->text_bytes = (uint16_t)text.len;
    tail = pos_ask_emit_pos_answered_products(out, answered, (uint32_t)text.len);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

static void pos_ask_categories_text(const call_request *call, pos_answered_categories *answered, core_str_t text,
                                    ev_out *out) {
    unsigned char *tail = NULL;
    answered->call = *call;
    answered->text_bytes = (uint16_t)text.len;
    tail = pos_ask_emit_pos_answered_categories(out, answered, (uint32_t)text.len);
    if (tail == NULL) return;
    if (text.len > 0u) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
}

static void pos_ask_closing(const call_request *call, uint8_t outcome, core_str_t text, ev_out *out) {
    pos_answered_products products = {.outcome = outcome};
    pos_answered_categories categories = {.outcome = outcome};
    if (pos_ask_answers_categories(call->ticket.tool)) {
        pos_ask_categories_text(call, &categories, text, out);
        return;
    }
    pos_ask_products_text(call, &products, text, out);
}

void pos_ask_answer_products(const pos_ask_run *run, pos_answered_products *answered, core_str_t text) {
    pos_ask_products_text(run->call, answered, text, run->out);
}

void pos_ask_answer_categories(const pos_ask_run *run, pos_answered_categories *answered) {
    pos_ask_categories_text(run->call, answered, (core_str_t){NULL, 0}, run->out);
}

void pos_ask_broken(const call_request *call, ev_out *out) {
    pos_ask_closing(call, POS_OUTCOME_BROKEN, core_str_from_cstr(pos_ask_internal_failure), out);
}

void pos_ask_refuse(const pos_ask_run *run) {
    pos_ask_closing(run->call, POS_OUTCOME_BAD_ARGUMENTS, core_buf_str(run->reader->text), run->out);
}

static bool pos_ask_ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool pos_ask_envelope_holds(const call_request *call) {
    if (!pos_ask_ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool pos_ask_open(pos_ask_work *work, const call_request *call, const ev_view *view, pos_ask_scratch *scratch) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (call->ticket.tool >= POS_TOOLS || tail_bytes != call->args_bytes) return false;
    (void)core_arena_init(&work->arena, scratch->arena, sizeof scratch->arena);
    (void)core_buf_init(&work->text, scratch->text, sizeof scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes},
                     &work->text);
}

void pos_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    pos_ask_scratch *scratch = ev_scratch(out, &scratch_bytes);
    pos_ask_work work;
    pos_ask_run run = {.call = event, .reader = &work.reader, .menu = pos_ask_read_menu(view), .out = out};
    (void)head;
    if (!pos_ask_envelope_holds(event)) return;
    if (run.menu == NULL || scratch == NULL || scratch_bytes < sizeof *scratch ||
        !pos_ask_open(&work, event, view, scratch)) {
        pos_ask_broken(event, out);
        return;
    }
    pos_ask_tools[event->ticket.tool](&run);
}
