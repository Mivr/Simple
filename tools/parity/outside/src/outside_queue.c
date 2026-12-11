#include <string.h>

#include "tools/parity/outside/src/outside_internal.h"

const char outside_icash_service[] = "icash";
const char outside_d1_service[] = "d1";
const char outside_viva_service[] = "viva";

void parity_outside_queue_clear(parity_outside_queue *queue) {
    if (queue != NULL) queue->count = 0;
}

bool parity_outside_queue_add(parity_outside_queue *queue, uint32_t step_index) {
    if (queue == NULL || queue->count >= PARITY_OUTSIDE_QUEUE || step_index >= CASE_STEPS) return false;
    queue->step[queue->count++] = step_index;
    return true;
}

static bool answers(const case_file *file, uint32_t step_index, const parity_outside_route *route) {
    const case_answer *answer = &file->step[step_index].answer;
    return core_str_eq(case_text(file, answer->service), core_str_from_cstr(route->service)) &&
           core_str_eq(case_text(file, answer->operation), parity_outside_operation(route));
}

bool parity_outside_queue_take(parity_outside_queue *queue, const case_file *file, const parity_outside_route *route,
                               uint32_t *step_index) {
    if (queue == NULL || file == NULL || route == NULL || route->service == NULL || step_index == NULL) return false;
    for (uint32_t slot = 0; slot < queue->count && slot < PARITY_OUTSIDE_QUEUE; slot++) {
        if (!answers(file, queue->step[slot], route)) continue;
        *step_index = queue->step[slot];
        memmove(&queue->step[slot], &queue->step[slot + 1u], (queue->count - slot - 1u) * sizeof queue->step[0]);
        queue->count--;
        return true;
    }
    return false;
}

void parity_outside_log(core_buf_t *log, uint32_t step_number, const parity_outside_route *route,
                        const parity_outside_request *request, uint32_t status) {
    if (log == NULL || route == NULL || route->service == NULL || request == NULL) return;
    core_buf_put_u64(log, step_number);
    core_buf_put_char(log, ' ');
    core_buf_put_str(log, core_str_from_cstr(route->service));
    core_buf_put_char(log, ' ');
    core_buf_put_str(log, parity_outside_operation(route));
    core_buf_put_char(log, ' ');
    core_buf_put_u64(log, status);
    core_buf_put_char(log, ' ');
    case_put_escaped(log, request->method);
    core_buf_put_char(log, ' ');
    case_put_escaped(log, request->path);
    core_buf_put_char(log, ' ');
    case_put_escaped(log, request->body);
    core_buf_put_char(log, '\n');
}
