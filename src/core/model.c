#include "model.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void model_dispose(model_state *state)
{
    if (state == NULL) {
        return;
    }
    free(state->blocks);
    *state = (model_state){0};
}

bool model_is_initialized(const model_state *state)
{
    return state != NULL && state->blocks != NULL;
}

bool model_validate(const model_state *state)
{
    if (state == NULL) {
        return false;
    }
    if (!model_is_initialized(state)) {
        return state->total_size == 0 && state->block_count == 0 &&
               state->next_id == 0 && state->next_fit_cursor == 0;
    }
    if (state->total_size == 0 || state->block_count == 0 ||
        state->block_count > state->total_size || state->next_id == 0 ||
        state->next_fit_cursor > state->total_size) {
        return false;
    }

    size_t end = 0;
    bool previous_free = false;
    for (size_t i = 0; i < state->block_count; ++i) {
        model_block block = state->blocks[i];
        if (block.start != end || block.size == 0 ||
            block.size > state->total_size - end) {
            return false;
        }
        if (block.id == 0) {
            if (previous_free) {
                return false;
            }
            previous_free = true;
        } else {
            if (block.id >= state->next_id) {
                return false;
            }
            for (size_t j = 0; j < i; ++j) {
                if (state->blocks[j].id == block.id) {
                    return false;
                }
            }
            previous_free = false;
        }
        end += block.size;
    }
    return end == state->total_size;
}

model_status model_init(model_state *state, int64_t size)
{
    if (state == NULL) {
        return MODEL_INVALID_STATE;
    }
    if (size <= 0 || (uint64_t)size > SIZE_MAX) {
        return MODEL_INVALID_SIZE;
    }
    model_block *blocks = malloc(sizeof(*blocks));
    if (blocks == NULL) {
        return MODEL_RESOURCE_ERROR;
    }
    blocks[0] = (model_block){.start = 0, .size = (size_t)size, .id = 0};
    model_state candidate = {
        .total_size = (size_t)size,
        .blocks = blocks,
        .block_count = 1,
        .next_id = 1,
        .next_fit_cursor = 0,
    };
    /* A região candidata só substitui o estado antigo depois de estar pronta. */
    model_dispose(state);
    *state = candidate;
    return MODEL_OK;
}

model_status model_copy(model_state *destination, const model_state *source)
{
    if (destination == NULL || !model_validate(source)) {
        return MODEL_INVALID_STATE;
    }
    if (destination == source) {
        return MODEL_OK;
    }
    model_state candidate = *source;
    candidate.blocks = NULL;
    if (model_is_initialized(source)) {
        if (source->block_count > SIZE_MAX / sizeof(*source->blocks)) {
            return MODEL_RESOURCE_ERROR;
        }
        size_t bytes = source->block_count * sizeof(*source->blocks);
        candidate.blocks = malloc(bytes);
        if (candidate.blocks == NULL) {
            return MODEL_RESOURCE_ERROR;
        }
        memcpy(candidate.blocks, source->blocks, bytes);
    }
    model_dispose(destination);
    *destination = candidate;
    return MODEL_OK;
}
