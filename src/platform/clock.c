#define _POSIX_C_SOURCE 200809L
#include "clock.h"

#include <errno.h>

int platform_clock_now(struct timespec *instant)
{
    if (instant == NULL) return EINVAL;
    return clock_gettime(CLOCK_MONOTONIC, instant) == 0 ? 0 : errno;
}

double platform_clock_elapsed(const struct timespec *start, const struct timespec *end)
{
    return (double)(end->tv_sec - start->tv_sec) +
           (double)(end->tv_nsec - start->tv_nsec) / 1000000000.0;
}
