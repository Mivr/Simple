#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/parity/readsweep/readsweep.h"

enum { UUID_HEX = 32 };

typedef enum { SHAPE_NUMBER = 0, SHAPE_UUID, SHAPE_FEEDBACK, SHAPE_PRODUCT } id_shape;

typedef struct line_rule {
    const char *prefix;
    const char *key;
    readsweep_kind kind;
    id_shape shape;
} line_rule;

static const line_rule rules[] = {
    {"people.person ", "id", READSWEEP_PEOPLE, SHAPE_NUMBER},
    {"calendar.event ", "id", READSWEEP_EVENTS, SHAPE_UUID},
    {"reservations.record ", "id", READSWEEP_RESERVATIONS, SHAPE_UUID},
    {"feedback.request ", "id", READSWEEP_FEEDBACK, SHAPE_FEEDBACK},
    {"invoices.record ", "id", READSWEEP_INVOICES, SHAPE_NUMBER},
    {"bank.request ", "id", READSWEEP_REQUESTS, SHAPE_NUMBER},
    {"pos.item ", "pos_id", READSWEEP_PRODUCTS, SHAPE_PRODUCT},
};

void readsweep_reset(readsweep_ids *ids) {
    memset(ids, 0, sizeof *ids);
}

static core_str_t value_of(core_str_t line, const char *key) {
    char pattern[READSWEEP_ID_BYTES];
    core_str_t value = {NULL, 0};
    size_t key_len = strlen(key);
    size_t found;
    pattern[0] = ' ';
    memcpy(pattern + 1, key, key_len);
    pattern[key_len + 1u] = '=';
    found = core_str_find(line, (core_str_t){pattern, key_len + 2u});
    if (found >= line.len) return value;
    value.ptr = line.ptr + found + key_len + 2u;
    value.len = 0;
    while (value.ptr + value.len < line.ptr + line.len && value.ptr[value.len] != ' ') value.len++;
    return value;
}

static bool all_digits(core_str_t text) {
    if (text.len == 0 || text.len > 10u) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (text.ptr[index] < '0' || text.ptr[index] > '9') return false;
    }
    return true;
}

static bool put_uuid(core_str_t hex, char *out) {
    size_t written = 0;
    if (hex.len != UUID_HEX) return false;
    for (size_t index = 0; index < UUID_HEX; index++) {
        if (index == 8u || index == 12u || index == 16u || index == 20u) out[written++] = '-';
        out[written++] = hex.ptr[index];
    }
    out[written] = 0;
    return true;
}

static bool put_text(const char *head, core_str_t tail, char *out) {
    size_t head_len = strlen(head);
    if (!all_digits(tail)) return false;
    memcpy(out, head, head_len);
    memcpy(out + head_len, tail.ptr, tail.len);
    out[head_len + tail.len] = 0;
    return true;
}

static bool shaped(core_str_t line, const line_rule *rule, char *out) {
    core_str_t value = value_of(line, rule->key);
    if (rule->shape == SHAPE_UUID) return put_uuid(value, out);
    if (rule->shape == SHAPE_FEEDBACK) return put_text("R-", value, out);
    if (rule->shape == SHAPE_NUMBER) return put_text("", value, out);
    if (value.len == 1u && value.ptr[0] == '0') return put_text("new-", value_of(line, "key"), out);
    return put_text("", value, out);
}

static void add_line(readsweep_ids *ids, core_str_t line) {
    for (size_t index = 0; index < sizeof rules / sizeof rules[0]; index++) {
        readsweep_list *list = &ids->lists[rules[index].kind];
        if (!core_str_starts_with(line, core_str_from_cstr(rules[index].prefix))) continue;
        if (list->count >= READSWEEP_IDS) {
            list->dropped++;
            return;
        }
        if (shaped(line, &rules[index], list->ids[list->count])) list->count++;
        return;
    }
}

void readsweep_collect(readsweep_ids *ids, core_str_t dump) {
    core_str_t line;
    core_str_t rest = dump;
    while (rest.len > 0) {
        if (!core_str_split_once(rest, (core_str_t){"\n", 1}, &line, &rest)) {
            line = rest;
            rest.len = 0;
        }
        add_line(ids, line);
    }
}
