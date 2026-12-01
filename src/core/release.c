#include "release.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static release_result release_at(model_state *state, size_t index)
{
    release_result result = {.status = MODEL_RESOURCE_ERROR};
    size_t first = index;
    size_t last = index;
    result.affected_block = state->blocks[index];
    if (first > 0 && state->blocks[first - 1].id == 0) {
        --first;
        result.merged_holes[result.merged_count++] = state->blocks[first];
    }
    if (last + 1 < state->block_count && state->blocks[last + 1].id == 0) {
        ++last;
        result.merged_holes[result.merged_count++] = state->blocks[last];
    }
    size_t start = state->blocks[first].start;
    size_t end = state->blocks[last].start + state->blocks[last].size;
    result.final_hole = (model_block){.start = start, .size = end - start, .id = 0};

    size_t new_count = state->block_count - (last - first);
    if (new_count > SIZE_MAX / sizeof(*state->blocks)) {
        return result;
    }
    model_block *candidate = malloc(new_count * sizeof(*candidate));
    if (candidate == NULL) {
        return result;
    }
    /* Prepara a coalescência inteira antes de substituir a lista publicada. */
    memcpy(candidate, state->blocks, first * sizeof(*candidate));
    candidate[first] = result.final_hole;
    size_t suffix_count = state->block_count - last - 1;
    memcpy(candidate + first + 1, state->blocks + last + 1,
           suffix_count * sizeof(*candidate));
    model_state next = *state;
    next.blocks = candidate;
    next.block_count = new_count;
    if (!model_validate(&next)) {
        free(candidate);
        result.status = MODEL_INVALID_STATE;
        return result;
    }
    free(state->blocks);
    *state = next;
    result.status = MODEL_OK;
    return result;
}

release_result release_by_id(model_state *state, int64_t id)
{
    release_result result = {.status = MODEL_INVALID_STATE};
    if (state == NULL || !model_validate(state)) {
        return result;
    }
    if (!model_is_initialized(state)) {
        result.status = MODEL_NOT_INITIALIZED;
        return result;
    }
    if (id <= 0) {
        result.status = MODEL_INVALID_ID;
        return result;
    }
    result.requested_id = (uint64_t)id;
    for (size_t i = 0; i < state->block_count; ++i) {
        if (state->blocks[i].id == result.requested_id) {
            release_result released = release_at(state, i);
            released.requested_id = result.requested_id;
            return released;
        }
    }
    result.status = MODEL_ID_NOT_FOUND;
    return result;
}

release_result release_by_address(model_state *state, int64_t address)
{
    release_result result = {.status = MODEL_INVALID_STATE};
    if (state == NULL || !model_validate(state)) {
        return result;
    }
    if (!model_is_initialized(state)) {
        result.status = MODEL_NOT_INITIALIZED;
        return result;
    }
    if (address < 0 || (uint64_t)address > SIZE_MAX) {
        result.status = MODEL_INVALID_ADDRESS;
        return result;
    }
    result.requested_address = (size_t)address;
    for (size_t i = 0; i < state->block_count; ++i) {
        if (state->blocks[i].id != 0 &&
            state->blocks[i].start == result.requested_address) {
            release_result released = release_at(state, i);
            released.requested_address = result.requested_address;
            return released;
        }
    }
    result.status = MODEL_ADDRESS_NOT_FOUND;
    return result;
}
