#ifndef RELEASE_H
#define RELEASE_H

#include "model.h"

typedef struct {
    model_status status;
    uint64_t requested_id;
    size_t requested_address;
    model_block affected_block;
    model_block merged_holes[2];
    size_t merged_count;
    model_block final_hole;
} release_result;

release_result release_by_id(model_state *state, int64_t id);
release_result release_by_address(model_state *state, int64_t address);

#endif
