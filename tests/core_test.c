#include "core/allocation.h"
#include "core/release.h"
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

static void test_release_and_coalescence(void)
{
    model_state state = {0};
    assert(model_init(&state, 64) == MODEL_OK);
    for (int i = 0; i < 4; ++i) {
        allocation_result allocation = allocation_first_fit(&state, i == 0 ? 10 : i == 1 ? 8 : i == 2 ? 6 : 4);
        assert(allocation.status == MODEL_OK);
        allocation_result_dispose(&allocation);
    }
    assert(state.next_fit_cursor == 28 && state.next_id == 5);
    release_result result = release_by_id(&state, 2);
    assert(result.status == MODEL_OK && result.affected_block.id == 2);
    assert(result.affected_block.start == 10 && result.affected_block.size == 8);
    assert(result.merged_count == 0 && result.final_hole.start == 10);
    assert(result.final_hole.size == 8 && model_validate(&state));
    char message[160];
    assert(text_release_message(&result, message, sizeof(message)) > 0);
    assert(strcmp(message, "Bloco id=2 liberado em @10 +8B") == 0);

    result = release_by_id(&state, 1);
    assert(result.status == MODEL_OK && result.merged_count == 1);
    assert(result.merged_holes[0].start == 10 && result.final_hole.start == 0);
    assert(result.final_hole.size == 18 && model_validate(&state));
    result = release_by_address(&state, 24);
    assert(result.status == MODEL_OK && result.merged_count == 1);
    assert(result.merged_holes[0].start == 28 && result.final_hole.start == 24);
    assert(result.final_hole.size == 40 && model_validate(&state));
    result = release_by_id(&state, 3);
    assert(result.status == MODEL_OK && result.merged_count == 2);
    assert(result.merged_holes[0].start == 0 && result.merged_holes[1].start == 24);
    assert(result.final_hole.start == 0 && result.final_hole.size == 64);
    assert(state.block_count == 1 && state.next_id == 5 && state.next_fit_cursor == 28);
    assert(model_validate(&state));
    allocation_result allocation = allocation_first_fit(&state, 1);
    assert(allocation.status == MODEL_OK && allocation.affected_block.id == 5);
    allocation_result_dispose(&allocation);
    model_dispose(&state);
}

static void test_release_equivalence_and_errors(void)
{
    model_state by_id = {0};
    model_state by_address = {0};
    assert(model_init(&by_id, 16) == MODEL_OK);
    allocation_result allocation = allocation_first_fit(&by_id, 8);
    assert(allocation.status == MODEL_OK);
    allocation_result_dispose(&allocation);
    assert(model_copy(&by_address, &by_id) == MODEL_OK);
    release_result result = release_by_id(&by_id, 1);
    assert(result.status == MODEL_OK);
    result = release_by_address(&by_address, 0);
    assert(result.status == MODEL_OK);
    assert(by_id.block_count == by_address.block_count);
    for (size_t i = 0; i < by_id.block_count; ++i) {
        assert(by_id.blocks[i].start == by_address.blocks[i].start);
        assert(by_id.blocks[i].size == by_address.blocks[i].size);
        assert(by_id.blocks[i].id == by_address.blocks[i].id);
    }
    assert(by_id.next_id == by_address.next_id && by_id.next_fit_cursor == by_address.next_fit_cursor);

    result = release_by_id(&by_id, 1);
    assert(result.status == MODEL_ID_NOT_FOUND);
    result = release_by_address(&by_id, 0);
    assert(result.status == MODEL_ADDRESS_NOT_FOUND);
    result = release_by_address(&by_id, 16);
    assert(result.status == MODEL_ADDRESS_NOT_FOUND);
    result = release_by_id(&by_id, 0);
    assert(result.status == MODEL_INVALID_ID);
    result = release_by_address(&by_id, -1);
    assert(result.status == MODEL_INVALID_ADDRESS);
    assert(by_id.block_count == 1 && by_id.blocks[0].size == 16);
    assert(by_id.next_id == 2 && by_id.next_fit_cursor == 8);
    assert(model_validate(&by_id));

    assert(model_init(&by_id, 16) == MODEL_OK);
    allocation = allocation_first_fit(&by_id, 8);
    assert(allocation.status == MODEL_OK);
    allocation_result_dispose(&allocation);
    result = release_by_address(&by_id, 1);
    assert(result.status == MODEL_ADDRESS_NOT_FOUND && by_id.blocks[0].id == 1);
    assert(model_validate(&by_id));
    model_dispose(&by_address);
    model_dispose(&by_id);
    result = release_by_id(&by_id, 1);
    assert(result.status == MODEL_NOT_INITIALIZED);
}

int main(void)
{
    test_init_and_copy();
    test_invalid_states();
    test_first_fit();
    test_first_fit_trace_and_errors();
    test_release_and_coalescence();
    test_release_equivalence_and_errors();
    puts("US-02/03/04: estado, First Fit e liberação válidos");
    return 0;
}
