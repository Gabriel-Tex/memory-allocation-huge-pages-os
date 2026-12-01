#include "benchmark.h"

#include "app/session.h"
#include "platform/clock.h"

#include <limits.h>
#include <stddef.h>
#include <string.h>

int benchmark_write_passages(page_region *region, size_t passages, size_t stride,
                              uint64_t *accesses)
{
    if (region == NULL || region->data == NULL || region->logical_size == 0 ||
        passages == 0 || stride == 0 || accesses == NULL) return -1;
    size_t positions = region->logical_size / stride;
    if (positions == 0 || positions > UINT64_MAX / passages) return -1;
    volatile unsigned char *data = region->data;
    for (size_t passage = 0; passage < passages; ++passage) {
        for (size_t index = 0; index < positions; ++index) {
            data[index * stride] = (unsigned char)(passage + index);
        }
    }
    *accesses = (uint64_t)positions * passages;
    return 0;
}

static void benchmark_check_data(const page_region *region, benchmark_mode_report *report)
{
    uint64_t hash = UINT64_C(14695981039346656037);
    int valid = 1;
    for (size_t offset = 0; offset < region->logical_size; ++offset) {
        unsigned char expected = offset % BENCHMARK_STRIDE == 0
            ? (unsigned char)(BENCHMARK_PASSAGES - 1 + offset / BENCHMARK_STRIDE)
            : session_pattern_byte(1, offset);
        if (region->data[offset] != expected) valid = 0;
        hash = (hash ^ region->data[offset]) * UINT64_C(1099511628211);
    }
    report->hash = hash;
    report->data_valid = valid;
}

static void benchmark_prepare(session *current, benchmark_mode_report *mode)
{
    session_status initialized = session_init_memory(current, BENCHMARK_LOGICAL_SIZE);
    mode->mapping = initialized.page;
    if (initialized.model_status != MODEL_OK || initialized.page.status != PAGE_OK) return;
    session_allocation_result allocation = session_allocate(current, BENCHMARK_LOGICAL_SIZE,
                                                              SESSION_FIRST);
    mode->mapping = allocation.page;
    model_status allocation_status = allocation.allocation.status;
    allocation_result_dispose(&allocation.allocation);
    if (allocation_status != MODEL_OK || allocation.page.status != PAGE_OK) return;
    if (current->state.block_count != 1 || current->state.blocks[0].id != 1 ||
        current->state.blocks[0].start != 0 ||
        current->state.blocks[0].size != BENCHMARK_LOGICAL_SIZE) return;
    mode->mapped_size = current->region.mapped_size;
    mode->inspection = page_region_inspect(&current->region);
    mode->ready = mode->inspection.status == PAGE_INSPECT_OK;
}

int benchmark_run(benchmark_report *report)
{
    if (report == NULL) return -1;
    *report = (benchmark_report){0};
    report->mode[0].inspection.status = PAGE_INSPECT_INVALID;
    report->mode[1].inspection.status = PAGE_INSPECT_INVALID;
    session current[2] = {{.mode = PAGE_MODE_NORMAL}, {.mode = PAGE_MODE_HUGE}};
    benchmark_prepare(&current[0], &report->mode[0]);
    if (report->mode[0].ready) benchmark_prepare(&current[1], &report->mode[1]);
    int both = report->mode[0].ready && report->mode[1].ready;
    for (size_t repetition = 0; repetition < BENCHMARK_REPETITIONS; ++repetition) {
        for (size_t position = 0; position < (both ? 2u : 1u); ++position) {
            size_t mode = both && repetition % 2 == 1 ? 1u - position : position;
            if (!report->mode[mode].ready) continue;
            struct timespec start, end;
            report->clock_error = platform_clock_now(&start);
            if (report->clock_error != 0) goto done;
            uint64_t accesses = 0;
            if (benchmark_write_passages(&current[mode].region, BENCHMARK_PASSAGES,
                                          BENCHMARK_STRIDE, &accesses) != 0) goto done;
            report->clock_error = platform_clock_now(&end);
            if (report->clock_error != 0) goto done;
            double seconds = platform_clock_elapsed(&start, &end);
            if (seconds <= 0 || accesses != UINT64_C(271360000)) goto done;
            report->mode[mode].seconds[repetition] = seconds;
            report->accesses_per_repetition = accesses;
        }
    }
    for (size_t mode = 0; mode < 2; ++mode) {
        if (report->mode[mode].ready) benchmark_check_data(&current[mode].region,
                                                             &report->mode[mode]);
    }
    report->equivalent = both && report->mode[0].data_valid &&
                         report->mode[1].data_valid &&
                         report->mode[0].hash == report->mode[1].hash;
done:
    for (size_t mode = 0; mode < 2; ++mode) {
        session_status disposed = session_dispose(&current[mode]);
        if (disposed.page.status != PAGE_OK) return -1;
    }
    return report->mode[0].ready && report->mode[0].data_valid &&
           report->clock_error == 0 && report->accesses_per_repetition == UINT64_C(271360000)
           ? 0 : -1;
}
