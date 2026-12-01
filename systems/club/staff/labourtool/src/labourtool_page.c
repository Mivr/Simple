#include "systems/club/staff/labourtool/src/labourtool_internal.h"

_Static_assert(LABOURTOOL_NOT_SHOWN_RESERVE < LABOURTOOL_TEXT_BUDGET, "the reserve leaves room for lines");

void labourtool_page_start(labourtool_page_t *page, core_buf_t *text, size_t offset) {
    page->text = text;
    page->offset = offset;
    page->index = 0;
    page->shown = 0;
    page->not_shown = 0;
    page->limit = LABOURTOOL_TEXT_BUDGET - LABOURTOOL_NOT_SHOWN_RESERVE;
    page->mark = core_buf_len(text);
}

void labourtool_page_begin(labourtool_page_t *page) {
    page->mark = core_buf_len(page->text);
}

void labourtool_page_end(labourtool_page_t *page) {
    size_t index = page->index++;
    core_buf_put_char(page->text, '\n');
    if (index < page->offset) {
        core_buf_truncate(page->text, page->mark);
        return;
    }
    if (page->not_shown > 0 || core_buf_len(page->text) > page->limit) {
        core_buf_truncate(page->text, page->mark);
        page->not_shown++;
        return;
    }
    page->shown++;
}

void labourtool_page_finish(const labourtool_page_t *page, const char *what) {
    if (page->not_shown == 0) return;
    core_buf_put_u64(page->text, page->not_shown);
    labourtool_put(page->text, what);
    labourtool_put(page->text, " not shown; call again with offset ");
    core_buf_put_u64(page->text, page->offset + page->shown);
    labourtool_put_line(page->text, ".");
}
