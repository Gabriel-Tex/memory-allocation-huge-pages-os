#ifndef TEXT_H
#define TEXT_H

#include "core/allocation.h"
#include "core/release.h"

#include <stddef.h>

int text_allocation_message(const allocation_result *result, char *buffer, size_t capacity);
int text_release_message(const release_result *result, char *buffer, size_t capacity);

#endif
