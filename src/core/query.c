#include "query.h"

static model_status query_check(const model_state *state)
{
    if (!model_validate(state)) {
        return MODEL_INVALID_STATE;
    }
    return model_is_initialized(state) ? MODEL_OK : MODEL_NOT_INITIALIZED;
}

model_status query_show(const model_state *state, query_view *view)
{
    if (view == NULL) {
        return MODEL_INVALID_STATE;
    }
    model_status status = query_check(state);
    if (status != MODEL_OK) {
        return status;
    }
    *view = (query_view){
        .total_size = state->total_size,
        .blocks = state->blocks,
        .block_count = state->block_count,
        .next_id = state->next_id,
        .next_fit_cursor = state->next_fit_cursor,
    };
    return MODEL_OK;
}

model_status query_stats(const model_state *state, query_statistics *statistics)
{
    if (statistics == NULL) {
        return MODEL_INVALID_STATE;
    }
    model_status status = query_check(state);
    if (status != MODEL_OK) {
        return status;
    }
    query_statistics candidate = {.total_size = state->total_size};
    for (size_t i = 0; i < state->block_count; ++i) {
        model_block block = state->blocks[i];
        if (block.id == 0) {
            candidate.free += block.size;
            ++candidate.hole_count;
            if (block.size > candidate.largest_hole) {
                candidate.largest_hole = block.size;
            }
        }
    }
    /* A cobertura integral validada torna livre o complemento exato de ocupado. */
    candidate.occupied = candidate.total_size - candidate.free;
    candidate.usage_percent = 100.0 * (double)candidate.occupied / (double)candidate.total_size;
    *statistics = candidate;
    return MODEL_OK;
}
