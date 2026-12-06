#include "tools/loggen/src/loggen_format.h"

enum { CALLER_COUNT = 16, TICKS_MAX = 86400 };

void loggen_put(loggen_t *gen, const char *text) {
    core_buf_put_str(&gen->unit, core_str_from_cstr(text));
}

void loggen_put_u64(loggen_t *gen, uint64_t value) {
    core_buf_put_u64(&gen->unit, value);
}

loggen_args loggen_with(uint64_t first, uint64_t second, uint64_t third) {
    loggen_args args = {first, second, third};
    return args;
}

void loggen_text(loggen_t *gen, const char *text, loggen_args args) {
    loggen_operands operands = {gen->config.seed, {args.first, args.second, args.third}};
    loggen_expand(&gen->unit, text, &operands);
}

static uint64_t caller_for(loggen_t *gen, loggen_call_kind kind) {
    uint64_t caller = 1u + loggen_mix(gen->config.seed, gen->credential_turn) % CALLER_COUNT;
    gen->credential_turn++;
    if (gen->config.variant == LOGGEN_FILL || (kind >= LOGGEN_CALL_FEEDBACK_REQUEST && kind <= LOGGEN_CALL_FEEDBACK_STATUS)) {
        return 1;
    }
    return caller;
}

void loggen_call_head(loggen_t *gen, loggen_call_kind kind, loggen_args args) {
    uint64_t caller = caller_for(gen, kind);
    loggen_put(gen, "call token:caller");
    loggen_put_padded(&gen->unit, caller, 2);
    loggen_put(gen, " ");
    loggen_put(gen, loggen_calls[kind].form);
    loggen_put(gen, " ");
    loggen_text(gen, loggen_calls[kind].arguments, args);
    gen->unit_steps++;
}

void loggen_call(loggen_t *gen, loggen_call_kind kind, loggen_args args) {
    loggen_call_head(gen, kind, args);
    loggen_put(gen, "\n");
}

void loggen_at(loggen_t *gen, int64_t clock) {
    loggen_put(gen, "at ");
    loggen_put_u64(gen, (uint64_t)clock);
    loggen_put(gen, "\n");
    gen->clock = clock;
}

void loggen_ticks(loggen_t *gen, uint32_t seconds) {
    uint32_t left = seconds;
    while (left > 0) {
        uint32_t step = left > TICKS_MAX ? TICKS_MAX : left;
        loggen_put(gen, "ticks ");
        loggen_put_u64(gen, step);
        loggen_put(gen, "\n");
        gen->unit_steps++;
        gen->clock += step;
        left -= step;
    }
}

void loggen_capture_booking(loggen_t *gen) {
    loggen_put(gen, "capture BOOKED \"Reservation \" \":\"\n");
    gen->unit_steps++;
}
