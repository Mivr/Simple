#include <string.h>

#include "lib/fmt/cred/src/cred_internal.h"

typedef struct {
    core_str_t bytes;
    const cred_source *source;
    cred_filled *filled;
    cred_area area;
    cred_frame frames[CRED_DEPTH];
    uint8_t open;
} cred_filling;

void cred_wipe(void *bytes, uint64_t length) {
    volatile unsigned char *target = bytes;
    for (uint64_t index = 0; index < length; index++) {
        target[index] = 0;
    }
}

static bool area_open(core_buf_t *out, cred_area *area) {
    if (out->data == NULL || out->cap == 0 || out->len >= out->cap) {
        return false;
    }
    area->bytes = (unsigned char *)out->data + out->len;
    area->room = out->cap - 1 - out->len;
    return true;
}

static void area_close(core_buf_t *out, const cred_area *area, cred_rc verdict) {
    uint64_t kept = verdict == CRED_OK ? area->end : 0;
    if (area->bytes == NULL) {
        return;
    }
    cred_wipe(area->bytes + kept, area->room + 1 - kept);
    out->len += kept;
}

static cred_rc append(cred_area *area, core_str_t text) {
    if (text.len > area->most) {
        return CRED_TOO_LONG;
    }
    if (text.len > area->room - area->end) {
        return CRED_TOO_LONG;
    }
    if (text.len > 0) {
        memmove(area->bytes + area->end, text.ptr, text.len);
    }
    area->end += text.len;
    return CRED_OK;
}

static bool in_groups_only(const cred_filling *filling) {
    for (uint8_t index = 0; index < filling->open; index++) {
        if (filling->frames[index].kind != CRED_GROUP) {
            return false;
        }
    }
    return true;
}

static void note_span(cred_filling *filling, uint64_t start, bool secret) {
    cred_filled *filled = filling->filled;
    if (!secret || !in_groups_only(filling) || filled->spans >= CRED_SEGMENTS || filling->area.end == start) {
        return;
    }
    filled->span_start[filled->spans] = (uint32_t)start;
    filled->span_bytes[filled->spans] = (uint32_t)(filling->area.end - start);
    filled->spans++;
}

static cred_rc take_operand(const cred_area *area, cred_frame *frame, bool secret) {
    frame->remaining--;
    frame->secret = frame->secret || secret;
    if (frame->remaining == 1) {
        frame->middle = area->end;
    }
    if (frame->kind == CRED_GROUP && area->end - frame->start > area->most) {
        return CRED_TOO_LONG;
    }
    return CRED_OK;
}

static cred_rc step_up(cred_filling *filling, cred_frame *frame, bool secret, bool *closed) {
    cred_rc verdict = take_operand(&filling->area, frame, secret);
    *closed = false;
    if (verdict != CRED_OK || frame->remaining > 0) {
        return verdict;
    }
    verdict = cred_apply(&filling->area, frame);
    if (verdict == CRED_OK) {
        filling->open--;
        *closed = true;
    }
    return verdict;
}

static cred_rc complete(cred_filling *filling, uint64_t start, bool secret) {
    for (;;) {
        cred_frame *frame;
        cred_rc verdict;
        bool closed = false;
        note_span(filling, start, secret);
        if (filling->open == 0) {
            return filling->area.end > filling->area.most ? CRED_TOO_LONG : CRED_OK;
        }
        frame = &filling->frames[filling->open - 1];
        verdict = step_up(filling, frame, secret, &closed);
        if (verdict != CRED_OK || !closed) {
            return verdict;
        }
        start = frame->start;
        secret = frame->secret;
    }
}

static cred_rc leaf(cred_filling *filling, uint64_t offset, cred_segment segment) {
    core_str_t text = cred_payload(filling->bytes, offset, segment);
    uint64_t start = filling->area.end;
    cred_rc verdict;
    if (segment.kind != CRED_LITERAL) {
        text = filling->source->lookup(filling->source->context, text, segment.kind == CRED_TAKEN);
        if (text.ptr == NULL || text.len == 0) {
            return CRED_NO_SECRET;
        }
        if (text.len > CRED_VALUE_MAX) {
            return CRED_TOO_LONG;
        }
    }
    verdict = append(&filling->area, text);
    return verdict == CRED_OK ? complete(filling, start, segment.kind != CRED_LITERAL) : verdict;
}

static cred_rc open_frame(cred_filling *filling, cred_segment segment) {
    cred_frame *frame;
    if (filling->open >= CRED_DEPTH) {
        return CRED_MALFORMED;
    }
    frame = &filling->frames[filling->open];
    memset(frame, 0, sizeof *frame);
    frame->kind = segment.kind;
    frame->remaining = segment.operands;
    frame->bytes = segment.bytes;
    frame->start = filling->area.end;
    frame->middle = filling->area.end;
    filling->open++;
    return CRED_OK;
}

static cred_rc run(cred_filling *filling) {
    uint64_t offset = 0;
    while (offset < filling->bytes.len) {
        cred_segment segment;
        cred_rc verdict;
        if (!cred_read_segment(filling->bytes, offset, &segment)) {
            return CRED_MALFORMED;
        }
        verdict = cred_is_leaf(segment.kind) ? leaf(filling, offset, segment) : open_frame(filling, segment);
        if (verdict != CRED_OK) {
            return verdict;
        }
        offset += CRED_HEADER_BYTES + cred_payload_bytes(segment);
    }
    return filling->open == 0 ? CRED_OK : CRED_MALFORMED;
}

static cred_rc start(core_str_t template_bytes, const cred_source *source, const cred_filled *filled) {
    cred_rc verdict = cred_check(template_bytes);
    if (verdict != CRED_OK) {
        return verdict;
    }
    if (source == NULL || source->lookup == NULL || filled->most == 0 || filled->most > CRED_BODY_MAX) {
        return CRED_MALFORMED;
    }
    return filled->out->overflow ? CRED_TOO_LONG : CRED_OK;
}

static void forget_spans(cred_filled *filled) {
    filled->spans = 0;
    memset(filled->span_start, 0, sizeof filled->span_start);
    memset(filled->span_bytes, 0, sizeof filled->span_bytes);
}

static cred_rc begin(cred_filling *filling, core_str_t template_bytes, const cred_source *source, cred_filled *filled) {
    cred_rc verdict;
    memset(filling, 0, sizeof *filling);
    filling->bytes = template_bytes;
    filling->source = source;
    filling->filled = filled;
    filling->area.most = filled->most;
    forget_spans(filled);
    verdict = start(template_bytes, source, filled);
    if (!area_open(filled->out, &filling->area) && verdict == CRED_OK) {
        verdict = CRED_TOO_LONG;
    }
    return verdict;
}

cred_rc cred_fill(core_str_t template_bytes, const cred_source *source, cred_filled *filled) {
    cred_filling filling;
    cred_rc verdict;
    if (filled == NULL || filled->out == NULL) {
        return CRED_MALFORMED;
    }
    verdict = begin(&filling, template_bytes, source, filled);
    if (verdict == CRED_OK) {
        verdict = run(&filling);
    }
    area_close(filled->out, &filling.area, verdict);
    if (verdict != CRED_OK) {
        forget_spans(filled);
    }
    return verdict;
}
