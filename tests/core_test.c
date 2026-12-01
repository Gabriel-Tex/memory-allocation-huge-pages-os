#include "core/allocation.h"
#include "presentation/text.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    model_block *blocks = malloc(2 * sizeof(*blocks));
    assert(blocks != NULL);
    blocks[0] = (model_block){0, 2, 0};
    blocks[1] = (model_block){2, 2, 0};
    free(state.blocks);
    state.blocks = blocks;
    state.block_count = 2;
    assert(!model_validate(&state));
    blocks[1].id = 1;
    state.next_id = 2;
    assert(model_validate(&state));
    blocks[1].start = 1;
    assert(!model_validate(&state));
    model_dispose(&state);
}

static void test_first_fit(void)
{
    model_state state = {0};
    char message[160];
    allocation_result result = allocation_first_fit(&state, 10);
    assert(result.status == MODEL_NOT_INITIALIZED);
    assert(text_allocation_message(&result, message, sizeof(message)) > 0);
    assert(strcmp(message, "Erro: inicialize a memória com init antes de alocar") == 0);
    allocation_result_dispose(&result);

    assert(model_init(&state, 64) == MODEL_OK);
    result = allocation_first_fit(&state, 10);
    assert(result.status == MODEL_OK && result.affected_block.id == 1);
    assert(result.affected_block.start == 0 && result.affected_block.size == 10);
    assert(result.chosen_hole.start == 0 && result.chosen_hole.size == 64);
    assert(result.examined_count == 1 && result.examined_holes[0].size == 64);
    assert(state.next_id == 2 && state.next_fit_cursor == 10);
    assert(model_validate(&state));
    allocation_result_dispose(&result);

    result = allocation_first_fit(&state, 8);
    assert(result.status == MODEL_OK && result.affected_block.id == 2);
    assert(result.affected_block.start == 10 && state.blocks[2].start == 18);
    assert(state.blocks[2].size == 46 && state.next_fit_cursor == 18);
    allocation_result_dispose(&result);

    result = allocation_first_fit(&state, 47);
    assert(result.status == MODEL_NO_SPACE && result.examined_count == 1);
    assert(result.free_total == 46 && result.largest_hole == 46);
    assert(text_allocation_message(&result, message, sizeof(message)) > 0);
    assert(strcmp(message, "Erro: sem espaço contíguo para 47 bytes (livre total: 46, maior buraco: 46)") == 0);
    assert(state.next_id == 3 && state.next_fit_cursor == 18 && model_validate(&state));
    allocation_result_dispose(&result);

    result = allocation_first_fit(&state, 46);
    assert(result.status == MODEL_OK && result.affected_block.id == 3);
    assert(result.affected_block.start == 18 && state.block_count == 3);
    assert(state.next_fit_cursor == 64 && model_validate(&state));
    allocation_result_dispose(&result);
    result = allocation_first_fit(&state, 1);
    assert(result.status == MODEL_NO_SPACE && result.free_total == 0);
    assert(result.largest_hole == 0 && result.examined_count == 0);
    allocation_result_dispose(&result);
    model_dispose(&state);
}

static void test_first_fit_trace_and_errors(void)
{
    model_state state = {0};
    assert(model_init(&state, 20) == MODEL_OK);
    model_block *blocks = malloc(5 * sizeof(*blocks));
    assert(blocks != NULL);
    blocks[0] = (model_block){0, 4, 0};
    blocks[1] = (model_block){4, 4, 1};
    blocks[2] = (model_block){8, 4, 0};
    blocks[3] = (model_block){12, 4, 2};
    blocks[4] = (model_block){16, 4, 0};
    free(state.blocks);
    state.blocks = blocks;
    state.block_count = 5;
    state.next_id = 3;
    state.next_fit_cursor = 16;
    assert(model_validate(&state));

    allocation_result result = allocation_first_fit(&state, 5);
    assert(result.status == MODEL_NO_SPACE && result.free_total == 12);
    assert(result.largest_hole == 4 && result.examined_count == 3);
    char message[160];
    assert(text_allocation_message(&result, message, sizeof(message)) > 0);
    assert(strcmp(message, "Erro: sem espaço contíguo para 5 bytes (livre total: 12, maior buraco: 4)") == 0);
    assert(state.next_id == 3 && state.next_fit_cursor == 16);
    allocation_result_dispose(&result);
    result = allocation_first_fit(&state, 3);
    assert(result.status == MODEL_OK && result.affected_block.start == 0);
    assert(result.examined_count == 1 && state.next_fit_cursor == 3);
    allocation_result_dispose(&result);
    result = allocation_first_fit(&state, 4);
    assert(result.status == MODEL_OK && result.affected_block.start == 8);
    assert(result.examined_count == 2 && result.examined_holes[0].start == 3);
    assert(result.examined_holes[1].start == 8 && state.next_fit_cursor == 12);
    allocation_result_dispose(&result);
    result = allocation_first_fit(&state, 0);
    assert(result.status == MODEL_INVALID_SIZE && state.next_id == 5);
    allocation_result_dispose(&result);
    result = allocation_first_fit(&state, -2);
    assert(result.status == MODEL_INVALID_SIZE && state.next_id == 5);
    allocation_result_dispose(&result);
    state.next_id = UINT64_MAX;
    result = allocation_first_fit(&state, 1);
    assert(result.status == MODEL_ID_EXHAUSTED && state.next_id == UINT64_MAX);
    allocation_result_dispose(&result);
    model_dispose(&state);
}

int main(void)
{
    test_init_and_copy();
    test_invalid_states();
    test_first_fit();
    test_first_fit_trace_and_errors();
    puts("US-02/03: estado lógico e First Fit válidos");
    return 0;
}
