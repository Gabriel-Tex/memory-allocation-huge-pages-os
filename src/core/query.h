#ifndef QUERY_H
#define QUERY_H

#include "model.h"

typedef struct {
    size_t total_size;
    const model_block *blocks;
    size_t block_count;
    uint64_t next_id;
    size_t next_fit_cursor;
} query_view;

typedef struct {
    size_t total_size;
    size_t occupied;
    size_t free;
    size_t hole_count;
    size_t largest_hole;
    double usage_percent;
} query_statistics;

/* A visão dos blocos vale até a próxima transição ou liberação do estado. */
model_status query_show(const model_state *state, query_view *view);
model_status query_stats(const model_state *state, query_statistics *statistics);

#endif
