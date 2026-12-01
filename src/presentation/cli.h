#ifndef CLI_H
#define CLI_H

#include "platform/page_region.h"

#include <stdio.h>

int cli_run_interactive(FILE *input, FILE *output, page_mode mode);
int cli_run_script(const char *path, FILE *output, page_mode mode);

#endif
