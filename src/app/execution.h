#ifndef EXECUTION_H
#define EXECUTION_H

#include "command.h"

typedef struct {
    command_kind kind;
    size_t line_number;
    session_compact_option option;
    model_status status;
    page_result page;
    allocation_result allocation;
    release_result release;
    compaction_result compaction;
    query_view view;
    query_statistics statistics;
} session_execution_result;

/* A visão de show vale até a próxima transição; listas do resultado pertencem ao chamador. */
session_execution_result session_execute(session *current, const command *item);
void session_execution_result_dispose(session_execution_result *result);

#endif
