#include "apps/demo/exit/load/demo_load.h"

#include <string.h>

#include "apps/demo/app/demo_app.h"

enum { LOAD_BATCH = 64 };

void demo_load_random(simrng_t *rng, uint32_t request, demo_load_ask *ask) {
    memset(ask, 0, sizeof *ask);
    ask->request = request;
    ask->counter = (uint32_t)(1u + simrng_below(rng, DEMO_LOAD_COUNTERS));
    ask->amount = (int32_t)simrng_below(rng, 2u * DEMO_LOAD_AMOUNT_SPAN + 1u) - DEMO_LOAD_AMOUNT_SPAN;
    ask->label_bytes = (uint16_t)simrng_below(rng, DESK_LABEL_MAX + 1u);
    for (uint16_t index = 0; index < ask->label_bytes; index++) {
        ask->label[index] = (char)('a' + simrng_below(rng, 26u));
    }
}

uint32_t demo_load_payload(const demo_load_ask *ask, unsigned char *payload, uint32_t cap) {
    desk_ask fixed = {.request = ask->request, .counter = ask->counter, .amount = ask->amount,
                      .label_bytes = ask->label_bytes, .reserved = {0, 0}};
    uint32_t label = ask->label_bytes > DESK_LABEL_MAX ? DESK_LABEL_MAX : ask->label_bytes;
    uint32_t len = (uint32_t)sizeof fixed + label;
    if (cap < len) return 0;
    memset(payload, 0, cap);
    memcpy(payload, &fixed, sizeof fixed);
    memcpy(payload + sizeof fixed, ask->label, label);
    return len;
}

evhost_rc demo_load_push(evhost *host, const demo_load_ask *ask) {
    _Alignas(8) unsigned char payload[DEMO_LOAD_PAYLOAD_BYTES];
    evhost_input input = {.system = DEMO_KIOSK, .kind = DESK_ASK, .len = 0, .payload = payload};
    input.len = demo_load_payload(ask, payload, sizeof payload);
    return evhost_push(host, &input);
}

evhost_rc demo_load_drain(evhost *host, demo_load_tally *tally) {
    evhost_rc result = EVHOST_OK;
    for (uint32_t round = 0; result == EVHOST_OK && round < DEMO_LOAD_ROUNDS; round++) {
        evhost_ran ran;
        result = evhost_run(host, &ran);
        if (result != EVHOST_OK) break;
        tally->groups++;
        tally->steps += ran.steps;
        tally->records += ran.records;
        tally->bytes += ran.bytes;
    }
    tally->result = result;
    return result;
}

bool demo_load_run(evhost *host, uint64_t seed, uint32_t asks, demo_load_tally *tally) {
    simrng_t rng;
    simrng_seed(&rng, seed);
    for (uint32_t index = 0; index < asks; index++) {
        demo_load_ask ask;
        demo_load_random(&rng, index % DEMO_LOAD_REQUESTS, &ask);
        if (demo_load_push(host, &ask) != EVHOST_OK) return false;
        tally->pushed++;
        if (tally->pushed % LOAD_BATCH == 0 && demo_load_drain(host, tally) != EVHOST_IDLE) return false;
    }
    return demo_load_drain(host, tally) == EVHOST_IDLE;
}
