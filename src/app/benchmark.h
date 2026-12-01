#ifndef BENCHMARK_H
#define BENCHMARK_H

#include "platform/page_inspection.h"

#include <stdint.h>

#define BENCHMARK_REPETITIONS 3u
#define BENCHMARK_PASSAGES 5000u
#define BENCHMARK_STRIDE 4096u
#define BENCHMARK_LOGICAL_SIZE (212u * 1024u * 1024u)

typedef struct {
    int ready;
    page_result mapping;
    page_inspection inspection;
    size_t mapped_size;
    double seconds[BENCHMARK_REPETITIONS];
    uint64_t hash;
    int data_valid;
} benchmark_mode_report;

typedef struct {
    benchmark_mode_report mode[2];
    uint64_t accesses_per_repetition;
    int clock_error;
    int equivalent;
} benchmark_report;

/* A carga escreve cada posição via ponteiro volatile, preservando a ordem de hugetest.c. */
int benchmark_write_passages(page_region *region, size_t passages, size_t stride,
                              uint64_t *accesses);
int benchmark_run(benchmark_report *report);

#endif
