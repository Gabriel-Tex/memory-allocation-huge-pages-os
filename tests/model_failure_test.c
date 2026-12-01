#include "core/allocation.h"

#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

static int fail_after = -1;

/* A substituição de malloc afeta somente este binário de teste. */
void *model_test_malloc(size_t size)
{
    if (fail_after == 0) {
        return NULL;
    }
    if (fail_after > 0) {
        --fail_after;
    }
    return malloc(size);
}

int main(void)
{
    model_state state = {0};
    model_state snapshot = {0};
    assert(model_init(&state, 64) == MODEL_OK);
    fail_after = 0;
    assert(model_init(&state, 32) == MODEL_RESOURCE_ERROR);
    assert(state.total_size == 64 && state.blocks[0].size == 64);
    assert(model_copy(&snapshot, &state) == MODEL_RESOURCE_ERROR);
    assert(!model_is_initialized(&snapshot));
    fail_after = -1;
    assert(model_copy(&snapshot, &state) == MODEL_OK);
    fail_after = 0;
    allocation_result result = allocation_first_fit(&state, 10);
    assert(result.status == MODEL_RESOURCE_ERROR && state.next_id == 1);
    assert(state.block_count == 1 && state.next_fit_cursor == 0);
    allocation_result_dispose(&result);
    fail_after = 1;
    result = allocation_first_fit(&state, 10);
    assert(result.status == MODEL_RESOURCE_ERROR && state.next_id == 1);
    assert(state.block_count == 1 && state.next_fit_cursor == 0);
    allocation_result_dispose(&result);
    fail_after = -1;
    model_dispose(&snapshot);
    model_dispose(&state);
    puts("US-02/03: falhas de preparação preservam o estado");
    return 0;
}
