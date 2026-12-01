#include "core/model.h"

#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

static int reject_allocation;

/* A substituição de malloc afeta somente este binário de teste. */
void *model_test_malloc(size_t size)
{
    return reject_allocation ? NULL : malloc(size);
}

int main(void)
{
    model_state state = {0};
    model_state snapshot = {0};
    assert(model_init(&state, 64) == MODEL_OK);
    reject_allocation = 1;
    assert(model_init(&state, 32) == MODEL_RESOURCE_ERROR);
    assert(state.total_size == 64 && state.blocks[0].size == 64);
    assert(model_copy(&snapshot, &state) == MODEL_RESOURCE_ERROR);
    assert(!model_is_initialized(&snapshot));
    reject_allocation = 0;
    assert(model_copy(&snapshot, &state) == MODEL_OK);
    model_dispose(&snapshot);
    model_dispose(&state);
    puts("US-02: falhas de preparação preservam o estado");
    return 0;
}
