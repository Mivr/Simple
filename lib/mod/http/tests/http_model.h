#ifndef LIB_MOD_HTTP_TESTS_HTTP_MODEL_H
#define LIB_MOD_HTTP_TESTS_HTTP_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"

enum { HTTP_MODEL_ROOM = 512 };

typedef struct http_model_answer {
    bool answers;
    bool retry;
    uint16_t status;
    uint8_t allow;
    uint8_t serve;
} http_model_answer;

typedef struct http_model_scene {
    const endpoints_rows *rows;
    const unsigned char *tail;
    uint32_t tail_bytes;
    int64_t time_us;
    bool complete;
} http_model_scene;

http_model_answer http_model_refused(const http_model_scene *scene, const http_refused *event);
http_model_answer http_model_received(const http_model_scene *scene, const http_received *event);
uint32_t http_model_bytes(http_model_answer answer, char *out);

#endif
