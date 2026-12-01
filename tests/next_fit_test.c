#include "core/allocation.h"
#include "core/release.h"
#include "presentation/text.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void assert_same_state(const model_state *left, const model_state *right)
{
    assert(left->total_size == right->total_size);
    assert(left->block_count == right->block_count);
    assert(left->next_id == right->next_id);
    assert(left->next_fit_cursor == right->next_fit_cursor);
    for (size_t i = 0; i < left->block_count; ++i) {
        assert(left->blocks[i].start == right->blocks[i].start);
        assert(left->blocks[i].size == right->blocks[i].size);
        assert(left->blocks[i].id == right->blocks[i].id);
    }
}

static void test_official_example(void)
{
    model_state state = {0};
    model_state snapshot = {0};
    assert(model_init(&state, 32) == MODEL_OK);
    for (int i = 0; i < 3; ++i) {
        allocation_result result = allocation_next_fit(&state, 8);
        assert(result.status == MODEL_OK && result.affected_block.id == (uint64_t)(i + 1));
        assert(result.affected_block.start == (size_t)(i * 8));
        assert(state.next_fit_cursor == (size_t)((i + 1) * 8));
        allocation_result_dispose(&result);
    }
    release_result released = release_by_id(&state, 1);
    assert(released.status == MODEL_OK && state.next_fit_cursor == 24);

    allocation_result result = allocation_next_fit(&state, 4);
    assert(result.status == MODEL_OK && result.affected_block.id == 4);
    assert(result.affected_block.start == 24 && state.next_fit_cursor == 28);
    assert(result.examined_count == 1 && result.examined_holes[0].start == 24);
    allocation_result_dispose(&result);
    result = allocation_next_fit(&state, 6);
    assert(result.status == MODEL_OK && result.affected_block.id == 5);
    assert(result.affected_block.start == 0 && state.next_fit_cursor == 6);
    assert(result.examined_count == 2 && result.examined_holes[0].start == 28);
    assert(result.examined_holes[1].start == 0);
    allocation_result_dispose(&result);

    assert(state.block_count == 6);
    assert(state.blocks[0].id == 5 && state.blocks[0].start == 0 && state.blocks[0].size == 6);
    assert(state.blocks[2].id == 2 && state.blocks[2].start == 8);
    assert(state.blocks[3].id == 3 && state.blocks[3].start == 16);
    assert(state.blocks[4].id == 4 && state.blocks[4].start == 24);
    assert(model_validate(&state));
    assert(model_copy(&snapshot, &state) == MODEL_OK);
    result = allocation_next_fit(&state, 5);
    assert(result.status == MODEL_NO_SPACE && result.free_total == 6);
    assert(result.largest_hole == 4 && result.examined_count == 2);
    assert(result.examined_holes[0].start == 6 && result.examined_holes[1].start == 28);
    char message[160];
    assert(text_allocation_message(&result, message, sizeof(message)) > 0);
    assert(strcmp(message, "Erro: sem espaço contíguo para 5 bytes (livre total: 6, maior buraco: 4)") == 0);
    assert_same_state(&state, &snapshot);
    allocation_result_dispose(&result);
    model_dispose(&snapshot);
    model_dispose(&state);
}

static void test_cursor_inside_hole_and_at_end(void)
{
    model_state state = {0};
    allocation_result result = allocation_next_fit(&state, 1);
    assert(result.status == MODEL_NOT_INITIALIZED);
    allocation_result_dispose(&result);
    assert(model_init(&state, 32) == MODEL_OK);
    result = allocation_first_fit(&state, 8);
    assert(result.status == MODEL_OK && state.next_fit_cursor == 8);
    allocation_result_dispose(&result);
    assert(release_by_id(&state, 1).status == MODEL_OK);
    assert(state.blocks[0].start == 0 && state.blocks[0].size == 32);
    assert(state.next_fit_cursor == 8);
    result = allocation_next_fit(&state, 4);
    assert(result.status == MODEL_OK && result.chosen_hole.start == 0);
    assert(result.affected_block.start == 0 && state.next_fit_cursor == 4);
    allocation_result_dispose(&result);

    assert(model_init(&state, 16) == MODEL_OK);
    result = allocation_first_fit(&state, 16);
    assert(result.status == MODEL_OK && state.next_fit_cursor == 16);
    allocation_result_dispose(&result);
    assert(release_by_id(&state, 1).status == MODEL_OK);
    assert(state.next_fit_cursor == 16);
    result = allocation_next_fit(&state, 5);
    assert(result.status == MODEL_OK && result.affected_block.start == 0);
    assert(state.next_fit_cursor == 5);
    allocation_result_dispose(&result);
    result = allocation_next_fit(&state, 0);
    assert(result.status == MODEL_INVALID_SIZE && state.next_fit_cursor == 5);
    allocation_result_dispose(&result);
    model_dispose(&state);
}

int main(void)
{
    test_official_example();
    test_cursor_inside_hole_and_at_end();
    puts("US-06: Next Fit circular válido");
    return 0;
}
