#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/ds/textparts/textparts.h"
#include "tools/convert/front/tests/front_build.h"
#include "tools/convert/front/tests/front_kit.h"

enum { FINDING_PERSON_AT = 0, FINDING_WEEK_AT = 4, FINDING_RULE_AT = 8, WEEK_BASE = 20000 };

static void store(uint8_t *bytes, uint32_t value) {
    for (uint32_t index = 0; index < 4; index++) bytes[index] = (uint8_t)(value >> (8u * index));
}

void build_subject(uint16_t kind, uint8_t seed, uint8_t *subject) {
    memset(subject, 0, OLD_NOTIFY_SUBJECT_BYTES);
    if (kind != BUILD_LABOUR_KIND) {
        store(subject, WEEK_BASE + seed);
        return;
    }
    store(subject + FINDING_PERSON_AT, 1u + seed);
    store(subject + FINDING_WEEK_AT, WEEK_BASE + seed);
    subject[FINDING_RULE_AT] = 2;
}

build_opened build_opened_of(uint16_t kind, uint8_t seed) {
    build_opened spec = {kind, seed, 20000 + seed, BUILD_NOW + seed, 0, "Late closing report"};
    return spec;
}

void build_log_opened(uint32_t corr, const build_opened *spec) {
    old_notify_opened_t old;
    memset(&old, 0, sizeof old);
    old.raised_utc = spec->raised;
    old.amount_cents = spec->amount;
    build_subject(spec->kind, spec->seed, old.subject);
    memcpy(old.title, spec->title, strlen(spec->title));
    old.night = spec->night;
    old.kind = spec->kind;
    convert_front_kit_log(OLD_NOTIFY_OPENED, corr, &old, sizeof old);
}

void build_log_done(uint32_t corr, uint32_t notification, uint16_t note_len, int64_t when) {
    old_notify_done_t old;
    memset(&old, 0, sizeof old);
    old.notification = notification;
    old.person = BUILD_PERSON;
    old.done_utc = when;
    old.note_len = note_len;
    convert_front_kit_log(OLD_NOTIFY_DONE, corr, &old, sizeof old);
}

void build_log_part(uint32_t corr, uint32_t notification, const char *note, uint8_t part) {
    textparts_part_t made;
    core_str_t text = {note, strlen(note)};
    if (!textparts_make(text, part, &made)) return;
    memset(made.owner, 0, sizeof made.owner);
    store(made.owner, notification);
    made.field = OLD_NOTIFY_NOTE_FIELD;
    convert_front_kit_log(OLD_NOTIFY_NOTE_SET, corr, &made, sizeof made);
}

void build_log_note(uint32_t corr, uint32_t notification, const char *note) {
    core_str_t text = {note, strlen(note)};
    size_t count = textparts_count(text);
    for (size_t part = 0; part < count; part++) build_log_part(corr, notification, note, (uint8_t)part);
}

void build_log_rejected(uint32_t corr, uint32_t notification, uint16_t command, uint8_t reason) {
    old_notify_rejected_t old;
    memset(&old, 0, sizeof old);
    old.notification = notification;
    old.command = command;
    old.reason = reason;
    convert_front_kit_log(OLD_NOTIFY_REJECTED, corr, &old, sizeof old);
}
