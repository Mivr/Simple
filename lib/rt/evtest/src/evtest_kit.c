#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/src/evtest_kit_internal.h"

static bool extra_holds(const evtest_kit_config *extra) {
    if (extra == NULL || (uintptr_t)extra->journal % EV_ALIGN != 0) return false;
    return extra->journal != NULL || extra->journal_bytes == 0;
}

evtest_refusal_info evtest_no_refusal(void) {
    evtest_refusal_info none = {.reason = EV_REFUSED_NONE, .instance = EV_NO_INSTANCE, .kind = EV_NO_KIND,
                                .emit_kind = EV_NO_KIND, .at_seq = 0, .module = NULL};
    return none;
}

static evtest_rc open_bench(evtest_kit *kit, const evtest_config *config, evwire_report *report) {
    const evtest_kit_config *extra = &kit->extra;
    evtest_shape shape = {.inputs = extra->inputs, .input_count = extra->input_count, .step_bytes = extra->step_bytes};
    evtest_rc result = evtest_open_shaped(&kit->bench, config, &shape, report);
    if (result == EVTEST_OK && !evtest_need_open(kit, extra->need)) {
        kit->bench.plan.built = false;
        return EVTEST_ARG;
    }
    return result;
}

evtest_rc evtest_kit_open(evtest_kit *kit, const evtest_config *config, const evtest_kit_config *extra,
                          evwire_report *report) {
    evtest_clean_report(report);
    if (kit == NULL) return EVTEST_ARG;
    kit->bench.plan.built = false;
    memset(&kit->extra, 0, sizeof kit->extra);
    kit->journal_used = 0;
    kit->refusal = evtest_no_refusal();
    kit->spoiled = false;
    evtest_kit_forget_delivery(kit);
    if (!extra_holds(extra)) return EVTEST_ARG;
    kit->extra = *extra;
    return open_bench(kit, config, report);
}

bool evtest_kit_usable(const evtest_kit *kit) {
    return kit != NULL && !kit->spoiled && evtest_ready(&kit->bench);
}

static const char *module_name(const evtest *bench, uint16_t instance) {
    const evplan_instance *found;
    if (instance == EV_NO_INSTANCE) return NULL;
    found = evplan_instance_at(&bench->plan, EVTEST_SYSTEM, instance);
    if (found == NULL || found->module == NULL) return NULL;
    return found->module->name;
}

void evtest_kit_note_refusal(evtest_kit *kit, const ev_step_refused *refused) {
    kit->refusal = (evtest_refusal_info){.reason = (ev_refusal)refused->reason, .instance = refused->module,
                                         .kind = refused->kind, .emit_kind = refused->emit_kind,
                                         .at_seq = refused->at_seq,
                                         .module = module_name(&kit->bench, refused->module)};
}

void evtest_kit_recover(evtest_kit *kit) {
    if (kit->extra.journal == NULL || !evtest_journal_refold(kit)) kit->spoiled = true;
}

evtest_refusal_info evtest_kit_refusal(const evtest_kit *kit) {
    if (kit == NULL || !evtest_ready(&kit->bench)) return evtest_no_refusal();
    return kit->refusal;
}

bool evtest_kit_spoiled(const evtest_kit *kit) {
    return kit != NULL && kit->spoiled;
}

evtest_rc evtest_kit_refold(evtest_kit *kit) {
    if (!evtest_kit_usable(kit)) return EVTEST_ARG;
    kit->refusal = evtest_no_refusal();
    return evtest_journal_refold(kit) ? EVTEST_OK : EVTEST_ARG;
}
