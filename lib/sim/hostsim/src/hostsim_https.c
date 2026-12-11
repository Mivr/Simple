#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/hostsim/src/hostsim_internal.h"

static bool fits(const hostsim_rule *rule, const https_wire *wire) {
    const hostsim_answer *answer = &rule->answer;
    if (answer->times != 0 && rule->used >= answer->times) return false;
    if (!core_str_eq(answer->host, wire->host)) return false;
    return answer->path.ptr == NULL || core_str_eq(answer->path, wire->path);
}

static hostsim_rule *rule_for(hostsim *sim, const https_wire *wire) {
    for (uint32_t index = 0; index < sim->rule_count; index++) {
        if (fits(&sim->rules[index], wire)) return &sim->rules[index];
    }
    return NULL;
}

static bool late(hostsim *sim, const hostsim_answer *answer, uint64_t deadline_ms) {
    uint64_t now = hostsim_now_of(sim);
    uint64_t room = deadline_ms > now ? deadline_ms - now : 0;
    if (answer->delay_ms <= room) {
        simclock_advance(&sim->clock, answer->delay_ms);
        return false;
    }
    simclock_advance(&sim->clock, room);
    return true;
}

static https_outcome answer_with(const hostsim_answer *answer, const https_exchange *call, https_reply *reply) {
    reply->exchanged = answer->exchanged;
    reply->status = answer->status;
    reply->retry_after_s = answer->retry_after_s;
    if (answer->outcome != HTTPS_ANSWERED) return (https_outcome)answer->outcome;
    if (answer->body.len > call->capacity) {
        reply->exchanged = 1;
        return HTTPS_TOO_LARGE;
    }
    if (answer->body.len > 0) memcpy(call->answer, answer->body.ptr, answer->body.len);
    reply->body_len = answer->body.len;
    return HTTPS_ANSWERED;
}

static void log_exchange(hostsim *sim, const hostsim_rule *rule) {
    uint32_t number = rule == NULL ? 0 : (uint32_t)(rule - sim->rules) + 1u;
    if (sim->exchanges < HOSTSIM_EXCHANGE_LOG) {
        sim->exchange_log[sim->exchanges] = (hostsim_exchange){.at_ms = hostsim_now_of(sim), .rule = number};
    }
    sim->exchanges++;
}

static https_outcome no_rule(hostsim *sim, const https_exchange *call, https_reply *reply) {
    if (sim->config.serve != NULL) return sim->config.serve(sim->config.serve_context, call, reply);
    sim->unmatched++;
    return HTTPS_UNREACHABLE;
}

static https_outcome exchange(void *context, const root_asked *asked) {
    hostsim *sim = context;
    const https_exchange *call = asked->exchange;
    https_reply *reply = asked->reply;
    hostsim_rule *rule;
    memset(reply, 0, sizeof *reply);
    if (call == NULL || call->wire == NULL) return HTTPS_UNREACHABLE;
    rule = rule_for(sim, call->wire);
    log_exchange(sim, rule);
    if (rule == NULL) return no_rule(sim, call, reply);
    rule->used++;
    if (late(sim, &rule->answer, call->deadline_ms)) {
        reply->exchanged = 1;
        return HTTPS_TIMEOUT;
    }
    return answer_with(&rule->answer, call, reply);
}

root_exchanger hostsim_transport(hostsim *sim) {
    return (root_exchanger){.context = sim, .exchange = exchange};
}

uint32_t hostsim_rule_add(hostsim *sim, const hostsim_answer *answer) {
    if (sim == NULL || answer == NULL || sim->rule_count >= HOSTSIM_RULES) return 0;
    if (answer->host.ptr == NULL || answer->outcome > HTTPS_BAD_ANSWER) return 0;
    sim->rules[sim->rule_count] = (hostsim_rule){.answer = *answer, .used = 0};
    sim->rule_count++;
    return sim->rule_count;
}

uint32_t hostsim_rule_used(const hostsim *sim, uint32_t rule) {
    if (sim == NULL || rule == 0 || rule > sim->rule_count) return 0;
    return sim->rules[rule - 1u].used;
}

uint64_t hostsim_exchanges(const hostsim *sim) {
    return sim == NULL ? 0 : sim->exchanges;
}

uint64_t hostsim_unmatched(const hostsim *sim) {
    return sim == NULL ? 0 : sim->unmatched;
}

const hostsim_exchange *hostsim_exchange_at(const hostsim *sim, uint32_t index) {
    if (sim == NULL || index >= HOSTSIM_EXCHANGE_LOG || index >= sim->exchanges) return NULL;
    return &sim->exchange_log[index];
}
