#include "core/allocation.h"
#include "core/compaction.h"
#include "core/release.h"

#include <assert.h>
#include <stdio.h>

static void allocate_first(model_state *state, int64_t size)
{
    allocation_result result = allocation_first_fit(state, size);
    assert(result.status == MODEL_OK);
    allocation_result_dispose(&result);
}

static void test_end_official_example(void)
{
    model_state state = {0};
    assert(model_init(&state, 64) == MODEL_OK);
    allocate_first(&state, 10);
    allocate_first(&state, 8);
    allocate_first(&state, 6);
    assert(release_by_id(&state, 2).status == MODEL_OK);
    assert(state.next_fit_cursor == 24 && state.next_id == 4);

    compaction_result result = compaction_end(&state);
    assert(result.status == MODEL_OK && result.cut == 2);
    assert(result.moved_count == 1 && result.moved_bytes == 6);
    assert(result.movements[0].origin.id == 3);
    assert(result.movements[0].origin.start == 18);
    assert(result.movements[0].destination.start == 10);
    assert(result.movements[0].destination.size == 6);
    assert(state.block_count == 3 && state.next_id == 4);
    assert(state.blocks[0].id == 1 && state.blocks[0].start == 0 && state.blocks[0].size == 10);
    assert(state.blocks[1].id == 3 && state.blocks[1].start == 10 && state.blocks[1].size == 6);
    assert(state.blocks[2].id == 0 && state.blocks[2].start == 16 && state.blocks[2].size == 48);
    assert(state.next_fit_cursor == 0 && model_validate(&state));
    compaction_result_dispose(&result);

    assert(release_by_address(&state, 18).status == MODEL_ADDRESS_NOT_FOUND);
    release_result released = release_by_address(&state, 10);
    assert(released.status == MODEL_OK && released.affected_block.id == 3);
    assert(released.final_hole.start == 10 && released.final_hole.size == 54);
    assert(model_validate(&state));
    model_dispose(&state);
}

static void test_end_edges(void)
{
    model_state state = {0};
    compaction_result result = compaction_end(&state);
    assert(result.status == MODEL_NOT_INITIALIZED);
    compaction_result_dispose(&result);
    assert(model_init(&state, 64) == MODEL_OK);
    result = compaction_end(&state);
    assert(result.status == MODEL_OK && result.moved_count == 0);
    assert(state.block_count == 1 && state.blocks[0].size == 64);
    compaction_result_dispose(&result);
    allocate_first(&state, 64);
    assert(state.next_fit_cursor == 64);
    result = compaction_end(&state);
    assert(result.status == MODEL_OK && result.moved_count == 0);
    assert(state.block_count == 1 && state.blocks[0].id == 1);
    assert(state.next_fit_cursor == 0 && model_validate(&state));
    compaction_result_dispose(&result);
    assert(release_by_id(&state, 1).status == MODEL_OK);
    assert(state.next_fit_cursor == 0);
    assert(model_init(&state, 64) == MODEL_OK);
    allocate_first(&state, 8);
    assert(release_by_id(&state, 1).status == MODEL_OK);
    assert(state.next_fit_cursor == 8);
    result = compaction_end(&state);
    assert(result.status == MODEL_OK && result.moved_count == 0);
    assert(state.next_fit_cursor == 0 && state.block_count == 1);
    compaction_result_dispose(&result);
    assert(model_init(&state, 64) == MODEL_OK);
    allocate_first(&state, 10);
    result = compaction_end(&state);
    assert(result.status == MODEL_OK && result.moved_count == 0);
    assert(result.moved_bytes == 0 && state.next_fit_cursor == 0);
    assert(state.block_count == 2 && state.blocks[1].size == 54);
    compaction_result_dispose(&result);
    assert(release_by_id(&state, 1).status == MODEL_OK);
    assert(model_validate(&state));
    model_dispose(&state);
}

static void test_init_official_example(void)
{
    model_state state = {0};
    assert(model_init(&state, 64) == MODEL_OK);
    allocate_first(&state, 10);
    allocate_first(&state, 8);
    allocate_first(&state, 6);
    assert(release_by_id(&state, 2).status == MODEL_OK);
    compaction_result result = compaction_init(&state);
    assert(result.status == MODEL_OK && result.cut == 0);
    assert(result.moved_count == 2 && result.moved_bytes == 16);
    assert(result.movements[0].origin.id == 1 && result.movements[0].origin.start == 0);
    assert(result.movements[0].destination.start == 48);
    assert(result.movements[1].origin.id == 3 && result.movements[1].origin.start == 18);
    assert(result.movements[1].destination.start == 58);
    assert(state.block_count == 3 && state.next_id == 4 && state.next_fit_cursor == 0);
    assert(state.blocks[0].id == 0 && state.blocks[0].start == 0 && state.blocks[0].size == 48);
    assert(state.blocks[1].id == 1 && state.blocks[1].start == 48 && state.blocks[1].size == 10);
    assert(state.blocks[2].id == 3 && state.blocks[2].start == 58 && state.blocks[2].size == 6);
    assert(model_validate(&state));
    compaction_result_dispose(&result);
    result = compaction_init(&state);
    assert(result.status == MODEL_OK && result.moved_count == 0 && result.moved_bytes == 0);
    assert(state.block_count == 3 && model_validate(&state));
    compaction_result_dispose(&result);
    assert(release_by_address(&state, 0).status == MODEL_ADDRESS_NOT_FOUND);
    release_result released = release_by_address(&state, 48);
    assert(released.status == MODEL_OK && released.affected_block.id == 1);
    assert(released.final_hole.start == 0 && released.final_hole.size == 58);
    model_dispose(&state);
}

static void test_init_edges(void)
{
    model_state state = {0};
    compaction_result result = compaction_init(&state);
    assert(result.status == MODEL_NOT_INITIALIZED);
    compaction_result_dispose(&result);
    assert(model_init(&state, 64) == MODEL_OK);
    allocate_first(&state, 8);
    assert(release_by_id(&state, 1).status == MODEL_OK);
    assert(state.next_fit_cursor == 8);
    result = compaction_init(&state);
    assert(result.status == MODEL_OK && result.moved_count == 0);
    assert(state.block_count == 1 && state.blocks[0].size == 64);
    assert(state.next_fit_cursor == 0 && model_validate(&state));
    compaction_result_dispose(&result);
    assert(model_init(&state, 64) == MODEL_OK);
    allocate_first(&state, 10);
    allocate_first(&state, 54);
    assert(state.next_fit_cursor == 64);
    result = compaction_init(&state);
    assert(result.status == MODEL_OK && result.moved_count == 0);
    assert(result.moved_bytes == 0 && state.block_count == 2);
    assert(state.blocks[0].id == 1 && state.blocks[1].id == 2);
    assert(state.next_fit_cursor == 0 && model_validate(&state));
    compaction_result_dispose(&result);
    model_dispose(&state);
}

static void test_opt_official_example(void)
{
    model_state state = {0};
    assert(model_init(&state, 64) == MODEL_OK);
    allocate_first(&state, 10);
    allocate_first(&state, 8);
    allocate_first(&state, 6);
    assert(release_by_id(&state, 2).status == MODEL_OK);
    compaction_result result = compaction_opt(&state);
    assert(result.status == MODEL_OK && result.cut == 2);
    assert(result.moved_count == 1 && result.moved_bytes == 6);
    assert(result.movements[0].origin.id == 3 && result.movements[0].origin.start == 18);
    assert(result.movements[0].destination.start == 10);
    assert(state.blocks[0].id == 1 && state.blocks[1].id == 3);
    assert(state.blocks[2].id == 0 && state.blocks[2].start == 16);
    assert(state.next_id == 4 && state.next_fit_cursor == 0 && model_validate(&state));
    compaction_result_dispose(&result);
    model_dispose(&state);
}

static void test_opt_middle_hole_and_edges(void)
{
    model_state state = {0};
    compaction_result result = compaction_opt(&state);
    assert(result.status == MODEL_NOT_INITIALIZED);
    compaction_result_dispose(&result);
    assert(model_init(&state, 32) == MODEL_OK);
    allocate_first(&state, 8);
    allocate_first(&state, 8);
    allocate_first(&state, 8);
    allocate_first(&state, 8);
    assert(release_by_id(&state, 2).status == MODEL_OK);
    assert(state.next_fit_cursor == 32);
    result = compaction_opt(&state);
    assert(result.status == MODEL_OK && result.cut == 1);
    assert(result.moved_count == 0 && result.moved_bytes == 0);
    assert(state.blocks[0].id == 1 && state.blocks[0].start == 0);
    assert(state.blocks[1].id == 0 && state.blocks[1].start == 8 && state.blocks[1].size == 8);
    assert(state.blocks[2].id == 3 && state.blocks[2].start == 16);
    assert(state.blocks[3].id == 4 && state.blocks[3].start == 24);
    assert(state.next_fit_cursor == 0 && model_validate(&state));
    compaction_result_dispose(&result);

    assert(model_init(&state, 32) == MODEL_OK);
    result = compaction_opt(&state);
    assert(result.status == MODEL_OK && result.cut == 0);
    assert(result.moved_count == 0 && state.block_count == 1);
    compaction_result_dispose(&result);
    allocate_first(&state, 8);
    allocate_first(&state, 24);
    result = compaction_opt(&state);
    assert(result.status == MODEL_OK && result.cut == 2);
    assert(result.moved_count == 0 && state.block_count == 2);
    assert(state.next_fit_cursor == 0 && model_validate(&state));
    compaction_result_dispose(&result);
    model_dispose(&state);
}

int main(void)
{
    test_end_official_example();
    test_end_edges();
    test_init_official_example();
    test_init_edges();
    test_opt_official_example();
    test_opt_middle_hole_and_edges();
    puts("US-11/12/13: compactações lógicas válidas");
    return 0;
}
