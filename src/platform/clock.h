#ifndef PLATFORM_CLOCK_H
#define PLATFORM_CLOCK_H

#include <time.h>

int platform_clock_now(struct timespec *instant);
double platform_clock_elapsed(const struct timespec *start, const struct timespec *end);

#endif
