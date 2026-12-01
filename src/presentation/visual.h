#ifndef VISUAL_H
#define VISUAL_H

#include "app/player.h"

#include <stddef.h>
#include <stdio.h>

int visual_render(FILE *output, const player *current, size_t columns,
                  size_t rows, size_t list_offset, size_t event_offset);
int visual_parse_interval(const char *text, double *seconds);
int visual_run(const char *initial_path, page_mode mode);

#endif
