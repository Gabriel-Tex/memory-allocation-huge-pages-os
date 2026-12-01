#include "core/model.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static void test_init_and_copy(void)
{
    model_state state = {0};
    model_state snapshot = {0};
    assert(model_validate(&state));
    assert(!model_is_initialized(&state));
    assert(model_copy(&snapshot, &state) == MODEL_OK);
    assert(!model_is_initialized(&snapshot));

    assert(model_init(&state, 64) == MODEL_OK);
    assert(model_validate(&state));
    assert(state.total_size == 64 && state.block_count == 1);
    assert(state.blocks[0].start == 0 && state.blocks[0].size == 64);
    assert(state.blocks[0].id == 0 && state.next_id == 1);
    assert(state.next_fit_cursor == 0);
    assert(model_copy(&snapshot, &state) == MODEL_OK);
    assert(snapshot.blocks != state.blocks);

    assert(model_init(&state, 0) == MODEL_INVALID_SIZE);
    assert(model_init(&state, -1) == MODEL_INVALID_SIZE);
    assert(state.total_size == 64 && state.blocks[0].size == 64);
    assert(model_init(&state, 32) == MODEL_OK);
    assert(state.total_size == 32 && state.next_id == 1);
    assert(state.next_fit_cursor == 0);
    assert(snapshot.total_size == 64 && snapshot.blocks[0].size == 64);
    assert(model_copy(&state, &snapshot) == MODEL_OK);
    assert(state.total_size == 64 && model_validate(&state));
    model_dispose(&snapshot);
    model_dispose(&state);
}

static void test_invalid_states(void)
{
    model_state state = {0};
    assert(model_init(&state, 4) == MODEL_OK);
    state.blocks[0].size = 3;
    assert(!model_validate(&state));
    state.blocks[0].size = 4;
    state.next_fit_cursor = 5;
    assert(!model_validate(&state));
    state.next_fit_cursor = 0;
    assert(model_validate(&state));
    model_dispose(&state);
}

int main(void)
{
    test_init_and_copy();
    test_invalid_states();
    puts("US-02: estado lógico válido");
    return 0;
}
