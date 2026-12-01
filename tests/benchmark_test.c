#include "app/benchmark.h"
#include "platform/clock.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    page_region region = {0};
    assert(page_region_create(&region, 4u * 4096u, PAGE_MODE_NORMAL).status == PAGE_OK);
    uint64_t accesses = 0;
    assert(benchmark_write_passages(&region, 5, 4096, &accesses) == 0);
    assert(accesses == 20);
    for (size_t i = 0; i < 4; ++i) {
        unsigned char value = 0;
        assert(page_region_read(&region, i * 4096, &value, 1).status == PAGE_OK);
        assert(value == (unsigned char)(4 + i));
        assert(page_region_read(&region, i * 4096 + 1, &value, 1).status == PAGE_OK);
        assert(value == 0);
    }
    assert(benchmark_write_passages(&region, 1, 0, &accesses) != 0);
    assert(accesses == 20);
    assert(page_region_destroy(&region).status == PAGE_OK);
    struct timespec start, end;
    assert(platform_clock_now(&start) == 0);
    assert(platform_clock_now(&end) == 0);
    assert(platform_clock_elapsed(&start, &end) >= 0);
    puts("US-23: carga pequena, ordem, acessos e relógio válidos");
    return 0;
}
