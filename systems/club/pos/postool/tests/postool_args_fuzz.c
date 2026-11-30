#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/pos/postool/tests/ptfx.h"

enum { ARGS_MAX = 8192, CALLS_PER_INPUT = 2 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static char fuzz_args[ARGS_MAX + 1];

static void require(bool ok) {
    if (!ok) abort();
}

static void require_utf8(const char *text) {
    size_t length = strlen(text), at = 0;
    while (at < length) {
        size_t step = json_utf8_seq_len((const unsigned char *)text + at, length - at);
        require(step != 0);
        at += step;
    }
}

static void prepare(uint8_t scenario) {
    require(ptfx_open());
    ptfx_menu();
    if ((scenario & 1u) != 0) require(ptfx_call(PTFX_REMOVE_PRODUCT, "{\"product_id\":18}"));
    if ((scenario & 2u) != 0) {
        require(ptfx_call(PTFX_ADD_PRODUCT, "{\"name\":\"Тоник\",\"category\":\"9\",\"price_cents\":320}"));
        ptfx_refused((scenario & 1u) != 0 ? 2 : 1, 1, "Refused by the fake POS");
    }
    if ((scenario & 4u) != 0) ptfx_pull_complete(25, 1);
    if ((scenario & 8u) != 0) ptfx_list_menu();
    if ((scenario & 16u) != 0) {
        require(ptfx_call(PTFX_ADD_CATEGORY, "{\"name\":\"Лятно меню\",\"order\":12}"));
        require(ptfx_call(PTFX_ADD_PRODUCT, "{\"name\":\"Ледена вода\",\"category\":\"Лятно меню\","
                                            "\"price_cents\":300,\"tax_group\":2,\"unit\":1}"));
    }
    if ((scenario & 48u) == 48u) ptfx_category_refused(1, 1, "Refused by the fake POS");
    require(ptfx_failures() == 0);
}

static void check_output(bool ok) {
    require(ok);
    require(strlen(ptfx_text()) <= POSTOOL_TEXT_BUDGET);
    require_utf8(ptfx_text());
    if (ptfx_error()) require(strlen(ptfx_text()) > 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    unsigned call;
    if (size < 2 || size - 2 > ARGS_MAX) return 0;
    memcpy(fuzz_args, data + 2, size - 2);
    fuzz_args[size - 2] = '\0';
    prepare(data[1]);
    for (call = 0; call < CALLS_PER_INPUT; call++) {
        unsigned tool = (data[0] + call * 3u) % PTFX_TOOLS;
        bool ok = ptfx_call(tool, fuzz_args);
        if (!ptfx_parsed()) return 0;
        check_output(ok);
    }
    check_output(ptfx_call(PTFX_LIST_PRODUCTS, "{\"include_retired\":true}"));
    check_output(ptfx_call(PTFX_GET_PRODUCT_CHANGE, NULL));
    check_output(ptfx_call(PTFX_LIST_CATEGORIES, NULL));
    return 0;
}
