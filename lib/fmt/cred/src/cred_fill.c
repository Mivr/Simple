#include <string.h>

#include "lib/fmt/cred/src/cred_internal.h"

typedef struct cred_filling {
    core_str_t bytes;
    const cred_source *source;
    cred_filled *filled;
    cred_area area;
    cred_frame frames[CRED_DEPTH];
    uint32_t forms;
    uint8_t open;
} cred_filling;

typedef struct cred_done {
    uint64_t start;
    uint8_t kind;
    bool secret;
    bool bare;
} cred_done;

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

static bool secret_form(const cred_done *done) {
    bool leaf = done->kind == CRED_SECRET || done->kind == CRED_TAKEN;
    return done->bare && (leaf || (done->kind >= CRED_BASE64 && done->kind <= CRED_PERCENT));
}

static void note_span(cred_filling *filling, const cred_done *done) {
    cred_filled *filled = filling->filled;
    if (!done->secret || !in_groups_only(filling) || filled->spans >= CRED_SEGMENTS || filling->area.end == done->start) {
        return;
    }
    if (secret_form(done)) {
        filling->forms |= (uint32_t)1 << filled->spans;
    }
    filled->span_start[filled->spans] = (uint32_t)done->start;
    filled->span_bytes[filled->spans] = (uint32_t)(filling->area.end - done->start);
    filled->spans++;
}

static cred_rc take_operand(const cred_area *area, cred_frame *frame, const cred_done *done) {
    frame->remaining--;
    frame->secret = frame->secret || done->secret;
    frame->bare = frame->bare || done->bare;
    if (frame->remaining == 1) {
        frame->middle = area->end;
    }
    if (frame->kind == CRED_GROUP && area->end - frame->start > area->most) {
        return CRED_TOO_LONG;
    }
    return CRED_OK;
}

static cred_rc step_up(cred_filling *filling, cred_frame *frame, const cred_done *done, bool *closed) {
    cred_rc verdict = take_operand(&filling->area, frame, done);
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

static cred_rc complete(cred_filling *filling, cred_done done) {
    for (;;) {
        cred_frame *frame;
        cred_rc verdict;
        bool closed = false;
        note_span(filling, &done);
        if (filling->open == 0) {
            return filling->area.end > filling->area.most ? CRED_TOO_LONG : CRED_OK;
        }
        frame = &filling->frames[filling->open - 1];
        verdict = step_up(filling, frame, &done, &closed);
        if (verdict != CRED_OK || !closed) {
            return verdict;
        }
        done = (cred_done){frame->start, frame->kind, frame->secret, frame->bare && frame->kind != CRED_HMAC_SHA256};
    }
}

static core_str_t looked_up(const cred_source *source, core_str_t name, uint8_t kind) {
    if (kind == CRED_IDENTITY && source->identity != NULL) {
        return source->identity(source->context, name);
    }
    return source->lookup(source->context, name, kind == CRED_TAKEN);
}

static cred_rc leaf(cred_filling *filling, uint64_t offset, cred_segment segment) {
    core_str_t text = cred_payload(filling->bytes, offset, segment);
    uint64_t start = filling->area.end;
    cred_rc verdict;
    bool secret;
    if (segment.kind != CRED_LITERAL) {
        text = looked_up(filling->source, text, segment.kind);
        if (text.ptr == NULL || text.len == 0) {
            return CRED_NO_SECRET;
        }
        if (text.len > CRED_VALUE_MAX) {
            return CRED_TOO_LONG;
        }
    }
    verdict = append(&filling->area, text);
    secret = segment.kind == CRED_SECRET || segment.kind == CRED_TAKEN;
    return verdict == CRED_OK ? complete(filling, (cred_done){start, segment.kind, secret, secret}) : verdict;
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

static cred_rc finish(cred_filled *filled, const cred_filling *filling, cred_rc verdict, uint32_t *forms) {
    area_close(filled->out, &filling->area, verdict);
    if (verdict != CRED_OK) {
        forget_spans(filled);
        return verdict;
    }
    *forms = filling->forms;
    return verdict;
}

cred_rc cred_fill_forms(core_str_t template_bytes, const cred_source *source, cred_filled *filled, uint32_t *forms) {
    cred_filling filling;
    cred_rc verdict;
    if (forms != NULL) {
        *forms = 0;
    }
    if (filled == NULL || filled->out == NULL) {
        return CRED_MALFORMED;
    }
    verdict = begin(&filling, template_bytes, source, filled);
    verdict = forms == NULL ? CRED_MALFORMED : verdict;
    if (verdict == CRED_OK) {
        verdict = run(&filling);
    }
    return finish(filled, &filling, verdict, forms);
}

cred_rc cred_fill(core_str_t template_bytes, const cred_source *source, cred_filled *filled) {
    uint32_t forms = 0;
    return cred_fill_forms(template_bytes, source, filled, &forms);
}
