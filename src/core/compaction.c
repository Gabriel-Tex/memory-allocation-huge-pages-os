#include "compaction.h"

#include <stdint.h>
#include <stdlib.h>

void compaction_result_dispose(compaction_result *result)
{
    if (result == NULL) {
        return;
    }
    free(result->movements);
    *result = (compaction_result){0};
}

static compaction_result compaction_for_cut(model_state *state, size_t cut)
{
    compaction_result result = {.status = MODEL_INVALID_STATE};
    if (state == NULL || !model_validate(state)) {
        return result;
    }
    if (!model_is_initialized(state)) {
        result.status = MODEL_NOT_INITIALIZED;
        return result;
    }
    size_t occupied_count = 0;
    size_t occupied_size = 0;
    size_t prefix_size = 0;
    for (size_t i = 0; i < state->block_count; ++i) {
        model_block block = state->blocks[i];
        if (block.id != 0) {
            occupied_size += block.size;
            if (occupied_count < cut) {
                prefix_size += block.size;
            }
            ++occupied_count;
        }
    }
    if (cut > occupied_count) {
        return result;
    }
    size_t free_size = state->total_size - occupied_size;
    if (occupied_count > SIZE_MAX / sizeof(*result.movements) ||
        occupied_count > SIZE_MAX / sizeof(*state->blocks) - (free_size != 0 ? 1u : 0u)) {
        result.status = MODEL_RESOURCE_ERROR;
        return result;
    }
    size_t new_count = occupied_count + (free_size != 0 ? 1u : 0u);
    model_block *candidate = malloc(new_count * sizeof(*candidate));
    if (candidate == NULL) {
        result.status = MODEL_RESOURCE_ERROR;
        return result;
    }
    if (occupied_count != 0) {
        result.movements = malloc(occupied_count * sizeof(*result.movements));
        if (result.movements == NULL) {
            free(candidate);
            result.status = MODEL_RESOURCE_ERROR;
            return result;
        }
    }

    /* Prefixo à esquerda, buraco único e sufixo à direita preservam a ordem. */
    size_t left_cursor = 0;
    size_t right_cursor = prefix_size + free_size;
    size_t occupied_index = 0;
    size_t destination_index = 0;
    for (size_t i = 0; i < state->block_count; ++i) {
        model_block original = state->blocks[i];
        if (original.id == 0) {
            continue;
        }
        if (occupied_index == cut && free_size != 0) {
            candidate[destination_index++] = (model_block){
                .start = left_cursor, .size = free_size, .id = 0,
            };
        }
        model_block destination = original;
        if (occupied_index < cut) {
            destination.start = left_cursor;
            left_cursor += original.size;
        } else {
            destination.start = right_cursor;
            right_cursor += original.size;
        }
        candidate[destination_index++] = destination;
        if (destination.start != original.start) {
            result.movements[result.moved_count++] = (compaction_movement){
                .origin = original, .destination = destination,
            };
            result.moved_bytes += original.size;
        }
        ++occupied_index;
    }
    if (cut == occupied_count && free_size != 0) {
        candidate[destination_index++] = (model_block){
            .start = left_cursor, .size = free_size, .id = 0,
        };
    }
    model_state next = *state;
    next.blocks = candidate;
    next.block_count = destination_index;
    next.next_fit_cursor = 0;
    if (!model_validate(&next)) {
        free(candidate);
        result.status = MODEL_INVALID_STATE;
        return result;
    }
    free(state->blocks);
    *state = next;
    result.status = MODEL_OK;
    result.cut = cut;
    return result;
}

compaction_result compaction_end(model_state *state)
{
    if (state == NULL || !model_validate(state) || !model_is_initialized(state)) {
        return compaction_for_cut(state, 0);
    }
    size_t occupied_count = 0;
    for (size_t i = 0; i < state->block_count; ++i) {
        occupied_count += state->blocks[i].id != 0;
    }
    return compaction_for_cut(state, occupied_count);
}

compaction_result compaction_init(model_state *state)
{
    return compaction_for_cut(state, 0);
}

compaction_result compaction_opt(model_state *state)
{
    if (state == NULL || !model_validate(state) || !model_is_initialized(state)) {
        return compaction_for_cut(state, 0);
    }
    size_t occupied_count = 0;
    size_t occupied_size = 0;
    for (size_t i = 0; i < state->block_count; ++i) {
        if (state->blocks[i].id != 0) {
            ++occupied_count;
            occupied_size += state->blocks[i].size;
        }
    }
    size_t free_size = state->total_size - occupied_size;
    size_t best_cost = SIZE_MAX;
    size_t best_cut = 0;
    size_t prefix_size = 0;
    size_t next_occupied = 0;
    for (size_t cut = 0; cut <= occupied_count; ++cut) {
        size_t left_cursor = 0;
        size_t right_cursor = prefix_size + free_size;
        size_t occupied_index = 0;
        size_t cost = 0;
        for (size_t i = 0; i < state->block_count; ++i) {
            model_block block = state->blocks[i];
            if (block.id == 0) {
                continue;
            }
            size_t destination;
            if (occupied_index < cut) {
                destination = left_cursor;
                left_cursor += block.size;
            } else {
                destination = right_cursor;
                right_cursor += block.size;
            }
            if (destination != block.start) {
                cost += block.size;
            }
            ++occupied_index;
        }
        /* Cortes crescentes fazem o empate escolher o maior k. */
        if (cost <= best_cost) {
            best_cost = cost;
            best_cut = cut;
        }
        if (cut < occupied_count) {
            while (state->blocks[next_occupied].id == 0) {
                ++next_occupied;
            }
            prefix_size += state->blocks[next_occupied].size;
            ++next_occupied;
        }
    }
    return compaction_for_cut(state, best_cut);
}
