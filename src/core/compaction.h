#ifndef COMPACTION_H
#define COMPACTION_H

#include "model.h"

typedef struct {
    model_block origin;
    model_block destination;
} compaction_movement;

typedef struct {
    model_status status;
    compaction_movement *movements;
    size_t moved_count;
    size_t moved_bytes;
    size_t cut;
} compaction_result;

/* O chamador libera movements com compaction_result_dispose, inclusive em erro. */
compaction_result compaction_end(model_state *state);
compaction_result compaction_init(model_state *state);
compaction_result compaction_opt(model_state *state);
void compaction_result_dispose(compaction_result *result);

#endif
