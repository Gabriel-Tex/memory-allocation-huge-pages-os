#ifndef VISUAL_H
#define VISUAL_H

#include "app/player.h"

#include <stddef.h>
#include <stdio.h>

int visual_render(FILE *output, const player *current, size_t columns,
                  size_t rows, size_t list_offset);

#endif
