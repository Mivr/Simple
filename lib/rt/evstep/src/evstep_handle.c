#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

static const ev_handler *handler_of(const evplan_instance *instance, uint16_t row) {
    const ev_module *module = instance == NULL ? NULL : instance->module;
    if (module == NULL || module->handlers == NULL || module->handler_count > EV_MAX_HANDLERS) return NULL;
    if (row >= module->handler_count) return NULL;
    return &module->handlers[row];
}

static bool turn_opens(evstep_work *work, const evplan_ref *ref, const ev_head *head) {
    evplan_instance *instance = evplan_instance_at(work->plan, work->system, ref->instance);
    const ev_handler *handler = handler_of(instance, ref->row);
    if (handler == NULL || handler->handle == NULL || head->len < handler->least) return false;
    memset(&work->turn, 0, sizeof work->turn);
    work->turn.active = true;
    work->turn.instance = instance;
    work->turn.handler = handler;
    work->turn.number = ref->instance;
    work->turn.kind = head->kind;
    work->turn.seq = head->seq;
    work->turn.scratch_bytes = instance->module->scratch_bytes;
    work->turn.first = work->end;
    return true;
}

static void open_view(evstep_work *work, evstep_blob_call *call, const ev_head *head, const unsigned char *payload) {
    ev_view *view = &work->turn.instance->view;
    const ev_entry *entry = work->turn.handler->entry;
    uint32_t fixed = entry == NULL ? head->len : entry->fixed_bytes;
    view->tail = fixed < head->len ? payload + fixed : NULL;
    view->tail_bytes = fixed < head->len ? head->len - fixed : 0;
    *call = (evstep_blob_call){.blobs = work->engine->blobs, .context = work->engine->blob_context,
                               .payload = payload, .len = head->len, .windows = 0, .work = work};
    view->blob = work->engine->blobs == NULL ? NULL : evstep_blob;
    view->host = work->engine->blobs == NULL ? NULL : call;
}

static void close_view(ev_view *view) {
    view->tail = NULL;
    view->tail_bytes = 0;
    view->blob = NULL;
    view->host = NULL;
}

static void prepare_memory(evstep_work *work) {
    if (work->engine->check_states) {
        evstep_guard_before(work);
        return;
    }
    if (work->turn.scratch_bytes > 0) memset(work->engine->scratch, 0, work->turn.scratch_bytes);
}

static void open_turn(evstep_work *work, evstep_blob_call *call, const ev_head *head, const unsigned char *payload) {
    uint64_t before;
    if (!work->engine->check_states) {
        open_view(work, call, head, payload);
        return;
    }
    before = evstep_view_terms(work);
    open_view(work, call, head, payload);
    evstep_view_moved(work, before);
    work->guard.plan = evstep_plan_now(work);
}

static void close_turn_view(evstep_work *work) {
    uint64_t before;
    if (!work->engine->check_states) {
        close_view(&work->turn.instance->view);
        return;
    }
    work->guard.plan_changed = evstep_plan_digest(work) != work->guard.plan;
    before = evstep_view_terms(work);
    close_view(&work->turn.instance->view);
    evstep_view_moved(work, before);
}

void evstep_handle(evstep_work *work, const evplan_ref *ref, const ev_head *head, const unsigned char *payload) {
    evstep_blob_call call;
    ev_head copy;
    if (!turn_opens(work, ref, head)) return;
    prepare_memory(work);
    open_turn(work, &call, head, payload);
    memcpy(&copy, head, sizeof copy);
    work->turn.handler->handle(&work->turn.instance->view, &copy, payload, &work->out);
    close_turn_view(work);
    evstep_close_turn(work);
    work->turn.active = false;
}
