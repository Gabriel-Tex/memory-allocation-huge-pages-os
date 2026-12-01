#ifndef COMMAND_H
#define COMMAND_H

#include "session.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef enum {
    COMMAND_INIT,
    COMMAND_ALLOC,
    COMMAND_FREE_ID,
    COMMAND_FREE_ADDR,
    COMMAND_SHOW,
    COMMAND_STATS,
    COMMAND_DEFRAG
} command_kind;

typedef struct {
    command_kind kind;
    int64_t value;
    session_fit fit;
    session_compact_option option;
    size_t line_number;
    char *source;
} command;

typedef enum {
    COMMAND_PARSE_OK,
    COMMAND_PARSE_SKIP,
    COMMAND_PARSE_UNKNOWN,
    COMMAND_PARSE_ARITY,
    COMMAND_PARSE_INTEGER,
    COMMAND_PARSE_RANGE,
    COMMAND_PARSE_ALGORITHM,
    COMMAND_PARSE_OPTION,
    COMMAND_PARSE_RESOURCE,
    COMMAND_PARSE_ENCODING,
    COMMAND_PARSE_IO
} command_parse_status;

typedef struct {
    command_parse_status status;
    size_t line_number;
    size_t expected;
    size_t received;
    command_kind kind;
} command_parse_result;

typedef struct {
    command *items;
    size_t count;
} command_script;

/* Em sucesso, o chamador libera source. Linhas ignoradas não produzem comando. */
command_parse_result command_parse_line(const char *line, size_t line_number, command *out);
command_parse_result command_load_script(FILE *input, command_script *out);
void command_dispose(command *item);
void command_script_dispose(command_script *script);

#endif
