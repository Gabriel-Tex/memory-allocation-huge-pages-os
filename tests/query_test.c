#include "core/allocation.h"
#include "core/query.h"
#include "core/release.h"

#include <assert.h>
#include <stdio.h>

static void test_empty_full_and_errors(void)
{
    model_state state = {0};
    query_view view = {0};
    query_statistics statistics = {0};
    assert(query_show(&state, &view) == MODEL_NOT_INITIALIZED);
    assert(query_stats(&state, &statistics) == MODEL_NOT_INITIALIZED);
    assert(view.blocks == NULL && statistics.total_size == 0);
    assert(query_show(&state, NULL) == MODEL_INVALID_STATE);
    assert(query_stats(&state, NULL) == MODEL_INVALID_STATE);

    assert(model_init(&state, 64) == MODEL_OK);
    assert(query_show(&state, &view) == MODEL_OK);
    assert(view.total_size == 64 && view.block_count == 1);
    assert(view.blocks[0].start == 0 && view.blocks[0].size == 64);
    assert(view.blocks[0].id == 0 && view.next_id == 1 && view.next_fit_cursor == 0);
    assert(query_stats(&state, &statistics) == MODEL_OK);
    assert(statistics.total_size == 64 && statistics.occupied == 0);
    assert(statistics.free == 64 && statistics.hole_count == 1);
    assert(statistics.largest_hole == 64 && statistics.usage_percent == 0.0);

    allocation_result allocation = allocation_first_fit(&state, 64);
    assert(allocation.status == MODEL_OK);
    allocation_result_dispose(&allocation);
    assert(query_stats(&state, &statistics) == MODEL_OK);
    assert(statistics.occupied == 64 && statistics.free == 0);
    assert(statistics.hole_count == 0 && statistics.largest_hole == 0);
    assert(statistics.usage_percent == 100.0);
    assert(statistics.occupied + statistics.free == statistics.total_size);

    state.blocks[0].size = 63;
    assert(query_stats(&state, &statistics) == MODEL_INVALID_STATE);
    assert(statistics.occupied == 64);
    state.blocks[0].size = 64;
    model_dispose(&state);
}

static void test_official_next_fit_final_state(void)
{
    model_state state = {0};
    model_state snapshot = {0};
    assert(model_init(&state, 32) == MODEL_OK);
    for (int i = 0; i < 3; ++i) {
        allocation_result result = allocation_next_fit(&state, 8);
        assert(result.status == MODEL_OK);
        allocation_result_dispose(&result);
    }
    assert(release_by_id(&state, 1).status == MODEL_OK);
    allocation_result result = allocation_next_fit(&state, 4);
    assert(result.status == MODEL_OK);
    allocation_result_dispose(&result);
    result = allocation_next_fit(&state, 6);
    assert(result.status == MODEL_OK);
    allocation_result_dispose(&result);
    assert(model_copy(&snapshot, &state) == MODEL_OK);

    query_view view = {0};
    query_statistics statistics = {0};
    assert(query_show(&state, &view) == MODEL_OK);
    assert(view.total_size == 32 && view.block_count == 6);
    assert(view.blocks[0].id == 5 && view.blocks[0].start == 0 && view.blocks[0].size == 6);
    assert(view.blocks[1].id == 0 && view.blocks[1].start == 6 && view.blocks[1].size == 2);
    assert(view.blocks[2].id == 2 && view.blocks[2].start == 8 && view.blocks[2].size == 8);
    assert(view.blocks[3].id == 3 && view.blocks[3].start == 16 && view.blocks[3].size == 8);
    assert(view.blocks[4].id == 4 && view.blocks[4].start == 24 && view.blocks[4].size == 4);
    assert(view.blocks[5].id == 0 && view.blocks[5].start == 28 && view.blocks[5].size == 4);
    assert(view.next_id == 6 && view.next_fit_cursor == 6);
    assert(query_stats(&state, &statistics) == MODEL_OK);
    assert(statistics.total_size == 32 && statistics.occupied == 26 && statistics.free == 6);
    assert(statistics.hole_count == 2 && statistics.largest_hole == 4);
    assert(statistics.usage_percent == 81.25);
    assert(statistics.occupied + statistics.free == statistics.total_size);

    assert(state.next_id == snapshot.next_id && state.next_fit_cursor == snapshot.next_fit_cursor);
    assert(state.block_count == snapshot.block_count);
    for (size_t i = 0; i < state.block_count; ++i) {
        assert(state.blocks[i].start == snapshot.blocks[i].start);
        assert(state.blocks[i].size == snapshot.blocks[i].size);
        assert(state.blocks[i].id == snapshot.blocks[i].id);
    }
    model_dispose(&snapshot);
    model_dispose(&state);
}

static void test_logical_size_only(void)
{
    model_state state = {0};
    query_statistics statistics = {0};
    assert(model_init(&state, 5001) == MODEL_OK);
    assert(query_stats(&state, &statistics) == MODEL_OK);
    assert(statistics.total_size == 5001 && statistics.free == 5001);
    model_dispose(&state);
}

int main(void)
{
    test_empty_full_and_errors();
    test_official_next_fit_final_state();
    test_logical_size_only();
    puts("US-07: mapa lógico e estatísticas válidos");
    return 0;
}
