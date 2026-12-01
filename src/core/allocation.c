#include "allocation.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    FIT_FIRST,
    FIT_BEST,
    FIT_WORST,
    FIT_NEXT
} fit_policy;

void allocation_result_dispose(allocation_result *result)
{
    if (result == NULL) {
        return;
    }
    free(result->examined_holes);
    *result = (allocation_result){0};
}

static allocation_result allocation_fit(model_state *state, int64_t size, fit_policy policy)
{
    allocation_result result = {.status = MODEL_INVALID_STATE};
    if (state == NULL || !model_validate(state)) {
        return result;
    }
    if (!model_is_initialized(state)) {
        result.status = MODEL_NOT_INITIALIZED;
        return result;
    }
    if (size <= 0 || (uint64_t)size > SIZE_MAX) {
        result.status = MODEL_INVALID_SIZE;
        return result;
    }
    result.requested_size = (size_t)size;

    size_t chosen_index = state->block_count;
    size_t hole_count = 0;
    for (size_t i = 0; i < state->block_count; ++i) {
        model_block block = state->blocks[i];
        if (block.id != 0) {
            continue;
        }
        if (block.size > SIZE_MAX - result.free_total) {
            result.status = MODEL_INVALID_STATE;
            return result;
        }
        result.free_total += block.size;
        if (block.size > result.largest_hole) {
            result.largest_hole = block.size;
        }
        if (policy == FIT_NEXT || policy != FIT_FIRST || chosen_index == state->block_count) {
            ++hole_count;
            /* A ordem crescente e a comparação estrita resolvem empates pelo menor endereço. */
            if (policy != FIT_NEXT && block.size >= result.requested_size &&
                (chosen_index == state->block_count ||
                 (policy == FIT_BEST && block.size < result.chosen_hole.size) ||
                 (policy == FIT_WORST && block.size > result.chosen_hole.size))) {
                chosen_index = i;
                result.chosen_hole = block;
            }
        }
    }

    if (hole_count > SIZE_MAX / sizeof(*result.examined_holes)) {
        result.status = MODEL_RESOURCE_ERROR;
        return result;
    }
    if (hole_count != 0) {
        result.examined_holes = malloc(hole_count * sizeof(*result.examined_holes));
        if (result.examined_holes == NULL) {
            result.status = MODEL_RESOURCE_ERROR;
            return result;
        }
        if (policy == FIT_NEXT) {
            size_t first_hole = state->block_count;
            size_t start_index = state->block_count;
            for (size_t i = 0; i < state->block_count; ++i) {
                model_block block = state->blocks[i];
                if (block.id != 0) {
                    continue;
                }
                if (first_hole == state->block_count) {
                    first_hole = i;
                }
                if (block.start + block.size > state->next_fit_cursor) {
                    start_index = i;
                    break;
                }
            }
            if (start_index == state->block_count) {
                start_index = first_hole;
            }
            if (start_index != state->block_count) {
                /* A rotação visita cada bloco uma vez; apenas buracos entram no rastreio. */
                for (size_t offset = 0; offset < state->block_count; ++offset) {
                    size_t tail = state->block_count - start_index;
                    size_t i = offset < tail ? start_index + offset : offset - tail;
                    model_block block = state->blocks[i];
                    if (block.id == 0) {
                        result.examined_holes[result.examined_count++] = block;
                        if (block.size >= result.requested_size) {
                            chosen_index = i;
                            result.chosen_hole = block;
                            break;
                        }
                    }
                }
            }
        } else {
            for (size_t i = 0; i < state->block_count && result.examined_count < hole_count; ++i) {
                if (state->blocks[i].id == 0) {
                    result.examined_holes[result.examined_count++] = state->blocks[i];
                }
            }
        }
    }

    if (chosen_index == state->block_count) {
        result.status = MODEL_NO_SPACE;
        return result;
    }
    if (state->next_id == UINT64_MAX) {
        result.status = MODEL_ID_EXHAUSTED;
        return result;
    }
    model_block allocated = {
        .start = result.chosen_hole.start,
        .size = result.requested_size,
        .id = state->next_id,
    };
    bool split = result.chosen_hole.size > result.requested_size;
    if (state->block_count > SIZE_MAX / sizeof(*state->blocks) - (split ? 1u : 0u)) {
        result.status = MODEL_RESOURCE_ERROR;
        return result;
    }
    size_t new_count = state->block_count + (split ? 1u : 0u);
    model_block *candidate = malloc(new_count * sizeof(*candidate));
    if (candidate == NULL) {
        result.status = MODEL_RESOURCE_ERROR;
        return result;
    }

    /* Monta a lista inteira antes de publicar a mudança de ID e ponteiro. */
    memcpy(candidate, state->blocks, chosen_index * sizeof(*candidate));
    candidate[chosen_index] = allocated;
    size_t suffix_index = chosen_index + 1;
    if (split) {
        candidate[suffix_index++] = (model_block){
            .start = allocated.start + allocated.size,
            .size = result.chosen_hole.size - allocated.size,
            .id = 0,
        };
    }
    size_t remaining = state->block_count - chosen_index - 1;
    memcpy(candidate + suffix_index, state->blocks + chosen_index + 1,
           remaining * sizeof(*candidate));
    model_state next = *state;
    next.blocks = candidate;
    next.block_count = new_count;
    next.next_id = state->next_id + 1;
    next.next_fit_cursor = allocated.start + allocated.size;
    if (!model_validate(&next)) {
        free(candidate);
        result.status = MODEL_INVALID_STATE;
        return result;
    }
    free(state->blocks);
    *state = next;
    result.affected_block = allocated;
    result.status = MODEL_OK;
    return result;
}

allocation_result allocation_first_fit(model_state *state, int64_t size)
{
    return allocation_fit(state, size, FIT_FIRST);
}

allocation_result allocation_best_fit(model_state *state, int64_t size)
{
    return allocation_fit(state, size, FIT_BEST);
}

allocation_result allocation_worst_fit(model_state *state, int64_t size)
{
    return allocation_fit(state, size, FIT_WORST);
}

allocation_result allocation_next_fit(model_state *state, int64_t size)
{
    return allocation_fit(state, size, FIT_NEXT);
}
