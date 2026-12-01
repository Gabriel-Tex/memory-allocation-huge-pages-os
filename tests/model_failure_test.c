#include "core/allocation.h"
#include "core/release.h"
#include "core/compaction.h"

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
    result = allocation_first_fit(&state, 8);
    assert(result.status == MODEL_OK);
    allocation_result_dispose(&result);
    fail_after = 0;
    release_result released = release_by_id(&state, 1);
    assert(released.status == MODEL_RESOURCE_ERROR);
    assert(state.next_id == 2 && state.next_fit_cursor == 8);
    assert(state.blocks[0].id == 1 && state.blocks[0].size == 8);
    assert(model_validate(&state));
    fail_after = 0;
    result = allocation_next_fit(&state, 4);
    assert(result.status == MODEL_RESOURCE_ERROR && state.next_id == 2);
    assert(state.next_fit_cursor == 8);
    allocation_result_dispose(&result);
    fail_after = 1;
    result = allocation_next_fit(&state, 4);
    assert(result.status == MODEL_RESOURCE_ERROR && state.next_id == 2);
    assert(state.next_fit_cursor == 8 && model_validate(&state));
    allocation_result_dispose(&result);
    fail_after = -1;
    assert(model_init(&state, 64) == MODEL_OK);
    result = allocation_first_fit(&state, 10);
    assert(result.status == MODEL_OK);
    allocation_result_dispose(&result);
    result = allocation_first_fit(&state, 8);
    assert(result.status == MODEL_OK);
    allocation_result_dispose(&result);
    result = allocation_first_fit(&state, 6);
    assert(result.status == MODEL_OK);
    allocation_result_dispose(&result);
    assert(release_by_id(&state, 2).status == MODEL_OK);
    fail_after = 0;
    compaction_result compacted = compaction_end(&state);
    assert(compacted.status == MODEL_RESOURCE_ERROR);
    compaction_result_dispose(&compacted);
    fail_after = 1;
    compacted = compaction_end(&state);
    assert(compacted.status == MODEL_RESOURCE_ERROR);
    compaction_result_dispose(&compacted);
    fail_after = 0;
    compacted = compaction_init(&state);
    assert(compacted.status == MODEL_RESOURCE_ERROR);
    compaction_result_dispose(&compacted);
    fail_after = 0;
    compacted = compaction_opt(&state);
    assert(compacted.status == MODEL_RESOURCE_ERROR);
    compaction_result_dispose(&compacted);
    fail_after = 1;
    compacted = compaction_opt(&state);
    assert(compacted.status == MODEL_RESOURCE_ERROR);
    compaction_result_dispose(&compacted);
    fail_after = 1;
    compacted = compaction_init(&state);
    assert(compacted.status == MODEL_RESOURCE_ERROR);
    compaction_result_dispose(&compacted);
    fail_after = -1;
    assert(state.next_id == 4 && state.next_fit_cursor == 24);
    assert(state.blocks[1].id == 0 && state.blocks[2].id == 3);
    assert(state.blocks[2].start == 18 && model_validate(&state));
    model_dispose(&snapshot);
    model_dispose(&state);
    puts("US-02/03/04/06/11/12/13: falhas de preparação preservam o estado");
    return 0;
}
