#include <string.h>

#include "lib/fmt/cred/src/cred_internal.h"

typedef struct {
    core_str_t bytes;
    const cred_source *source;
    cred_area area;
    cred_frame frames[CRED_OPEN_MAX];
    uint8_t open;
} cred_filling;

void cred_wipe(unsigned char *bytes, uint64_t length) {
    volatile unsigned char *target = bytes;
    for (uint64_t index = 0; index < length; index++) {
        target[index] = 0;
    }
}

static bool area_open(core_buf_t *out, cred_area *area) {
    memset(area, 0, sizeof *area);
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
    if (text.len > area->room - area->end) {
        return CRED_TOO_LONG;
    }
    if (text.len > 0) {
        memmove(area->bytes + area->end, text.ptr, text.len);
    }
    area->end += text.len;
    return CRED_OK;
}

static cred_rc take_operand(const cred_area *area, cred_frame *frame) {
    frame->remaining--;
    if (frame->remaining == 1) {
        frame->middle = area->end;
    }
    if (frame->kind == CRED_GROUP && area->end - frame->start > CRED_OUT_MAX) {
        return CRED_TOO_LONG;
    }
    return CRED_OK;
}

static cred_rc complete(cred_filling *filling) {
    while (filling->open > 0) {
        cred_frame *frame = &filling->frames[filling->open - 1];
        cred_rc verdict = take_operand(&filling->area, frame);
        if (verdict != CRED_OK || frame->remaining > 0) {
            return verdict;
        }
        verdict = cred_apply(&filling->area, frame);
        if (verdict != CRED_OK) {
            return verdict;
        }
        filling->open--;
    }
    return filling->area.end > CRED_OUT_MAX ? CRED_TOO_LONG : CRED_OK;
}

static cred_rc leaf(cred_filling *filling, uint64_t offset, cred_segment segment) {
    core_str_t text = cred_payload(filling->bytes, offset, segment);
    cred_rc verdict;
    if (segment.kind != CRED_LITERAL) {
        text = filling->source->lookup(filling->source->context, text, segment.kind == CRED_TAKEN);
        if (text.ptr == NULL || text.len == 0) {
            return CRED_NO_SECRET;
        }
    }
    if (text.len > CRED_OUT_MAX) {
        return CRED_TOO_LONG;
    }
    verdict = append(&filling->area, text);
    return verdict == CRED_OK ? complete(filling) : verdict;
}

static cred_rc open_frame(cred_filling *filling, cred_segment segment) {
    cred_frame *frame;
    if (filling->open >= CRED_OPEN_MAX) {
        return CRED_MALFORMED;
    }
    frame = &filling->frames[filling->open];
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

static cred_rc start(core_str_t template_bytes, const cred_source *source, const core_buf_t *out) {
    cred_rc verdict = cred_check(template_bytes);
    if (verdict != CRED_OK) {
        return verdict;
    }
    if (source == NULL || source->lookup == NULL) {
        return CRED_MALFORMED;
    }
    return out->overflow ? CRED_TOO_LONG : CRED_OK;
}

cred_rc cred_fill(core_str_t template_bytes, const cred_source *source, core_buf_t *out) {
    cred_filling filling;
    cred_rc verdict;
    if (out == NULL) {
        return CRED_MALFORMED;
    }
    memset(&filling, 0, sizeof filling);
    filling.bytes = template_bytes;
    filling.source = source;
    verdict = start(template_bytes, source, out);
    if (!area_open(out, &filling.area) && verdict == CRED_OK) {
        verdict = CRED_TOO_LONG;
    }
    if (verdict == CRED_OK) {
        verdict = run(&filling);
    }
    area_close(out, &filling.area, verdict);
    return verdict;
}
