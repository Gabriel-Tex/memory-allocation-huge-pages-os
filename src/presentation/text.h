#ifndef TEXT_H
#define TEXT_H

#include "core/allocation.h"
#include "core/release.h"
#include "platform/page_region.h"
#include "app/execution.h"

#include <stddef.h>
#include <stdio.h>

int text_allocation_message(const allocation_result *result, char *buffer, size_t capacity);
int text_release_message(const release_result *result, char *buffer, size_t capacity);
int text_page_message(page_result result, page_mode mode, char *buffer, size_t capacity);
int text_print_stats(FILE *output, const query_statistics *statistics);
int text_print_map(FILE *output, const query_view *view,
                   const query_statistics *statistics);
int text_print_execution(FILE *output, const session_execution_result *result,
                         const session *current, int line_on_error);
int text_print_parse_error(FILE *output, command_parse_result result);

#endif
