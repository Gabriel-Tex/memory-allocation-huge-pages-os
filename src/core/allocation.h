#ifndef ALLOCATION_H
#define ALLOCATION_H

#include "model.h"

typedef struct {
    model_status status;
    size_t requested_size;
    model_block affected_block;
    model_block chosen_hole;
    model_block *examined_holes;
    size_t examined_count;
    size_t free_total;
    size_t largest_hole;
} allocation_result;

/* O chamador libera examined_holes com allocation_result_dispose, inclusive em erro. */
allocation_result allocation_first_fit(model_state *state, int64_t size);
allocation_result allocation_best_fit(model_state *state, int64_t size);
allocation_result allocation_worst_fit(model_state *state, int64_t size);
allocation_result allocation_next_fit(model_state *state, int64_t size);
void allocation_result_dispose(allocation_result *result);

#endif
