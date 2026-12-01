#include "systems/club/books/closetool/src/closetool_internal.h"

_Static_assert(CLOSETOOL_NOT_SHOWN_RESERVE < CLOSETOOL_TEXT_BUDGET, "the reserve leaves room for rows");

void closetool_page_start(closetool_page_t *page, core_buf_t *text, size_t offset) {
    page->text = text;
    page->offset = offset;
    page->index = 0;
    page->shown = 0;
    page->not_shown = 0;
    page->limit = CLOSETOOL_TEXT_BUDGET - CLOSETOOL_NOT_SHOWN_RESERVE;
    page->mark = core_buf_len(text);
}

void closetool_page_begin(closetool_page_t *page) {
    page->mark = core_buf_len(page->text);
}

void closetool_page_end(closetool_page_t *page) {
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

void closetool_page_finish(const closetool_page_t *page) {
    if (page->not_shown == 0) return;
    core_buf_put_u64(page->text, page->not_shown);
    closetool_put(page->text, " more rows not shown; call again with offset ");
    core_buf_put_u64(page->text, page->offset + page->shown);
    closetool_put_line(page->text, ".");
}
