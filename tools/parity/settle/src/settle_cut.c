#include "tools/parity/settle/settle.h"
#include "tools/parity/settle/src/settle_internal.h"

enum { STATUS_WORD = 3, METHOD_WORD = 4, PATH_WORD = 5 };

static bool status_cut(core_str_t line) {
    core_str_t status;
    return settle_word_at(line, STATUS_WORD, &status) && core_str_eq(status, core_str_from_cstr("0"));
}

static bool same_word(core_str_t first, core_str_t second, uint32_t index) {
    core_str_t one;
    core_str_t other;
    return settle_word_at(first, index, &one) && settle_word_at(second, index, &other) && core_str_eq(one, other);
}

static bool retries(core_str_t cut, core_str_t later) {
    settle_exchange cut_item;
    settle_exchange later_item;
    if (status_cut(later) || !settle_exchange_of(cut, &cut_item) || !settle_exchange_of(later, &later_item)) return false;
    return core_str_eq(cut_item.call, later_item.call) && same_word(cut, later, METHOD_WORD) && same_word(cut, later, PATH_WORD);
}

static bool retried(const settle_poll *poll, uint32_t cut, uint32_t end) {
    for (uint32_t index = cut + 1u; index < end; index++) {
        const settle_pair *pair = &poll->pair[index];
        if (pair->has_new && retries(poll->pair[cut].new_text, pair->new_text)) return true;
    }
    return false;
}

static uint32_t cuts_in(const settle_poll *poll, uint32_t first, uint32_t end, uint32_t *cut) {
    uint32_t found = 0;
    for (uint32_t index = first; index < end; index++) {
        const settle_pair *pair = &poll->pair[index];
        if (pair->has_old && status_cut(pair->old_text)) return 0;
        if (!pair->has_new || !status_cut(pair->new_text)) continue;
        *cut = index;
        found++;
    }
    return found;
}

bool settle_cut_find(const settle_poll *poll, uint32_t first, uint32_t count, uint32_t *cut) {
    uint32_t end = first + count;
    if (poll == NULL || cut == NULL || end > poll->pairs || end < first) return false;
    if (cuts_in(poll, first, end, cut) != 1u) return false;
    return retried(poll, *cut, end);
}
