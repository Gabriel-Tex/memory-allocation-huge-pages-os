#ifndef MODEL_H
#define MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    size_t start;
    size_t size;
    uint64_t id; /* Zero representa um buraco livre. */
} model_block;

typedef struct {
    size_t total_size;
    model_block *blocks;
    size_t block_count;
    uint64_t next_id;
    size_t next_fit_cursor;
} model_state;

typedef enum {
    MODEL_OK,
    MODEL_NOT_INITIALIZED,
    MODEL_INVALID_SIZE,
    MODEL_NO_SPACE,
    MODEL_ID_EXHAUSTED,
    MODEL_INVALID_ID,
    MODEL_INVALID_ADDRESS,
    MODEL_ID_NOT_FOUND,
    MODEL_ADDRESS_NOT_FOUND,
    MODEL_RESOURCE_ERROR,
    MODEL_INVALID_STATE,
    MODEL_INVALID_OPTION
} model_status;

void model_dispose(model_state *state);
bool model_is_initialized(const model_state *state);
bool model_validate(const model_state *state);
model_status model_init(model_state *state, int64_t size);
model_status model_copy(model_state *destination, const model_state *source);

#endif
