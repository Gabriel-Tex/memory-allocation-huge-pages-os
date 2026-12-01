#include "execution.h"

void session_execution_result_dispose(session_execution_result *result)
{
    if (result != NULL) {
        allocation_result_dispose(&result->allocation);
        compaction_result_dispose(&result->compaction);
        *result = (session_execution_result){0};
    }
}

session_execution_result session_execute(session *current, const command *item)
{
    session_execution_result result = {
        .status = MODEL_INVALID_STATE,
        .page = {.status = PAGE_OK},
    };
    if (item == NULL || current == NULL) {
        return result;
    }
    result.kind = item->kind;
    result.line_number = item->line_number;
    result.option = item->option;
    switch (item->kind) {
    case COMMAND_INIT: {
        session_status initialized = session_init_memory(current, item->value);
        result.status = initialized.model_status;
        result.page = initialized.page;
        break;
    }
    case COMMAND_ALLOC: {
        session_allocation_result allocated = session_allocate(current, item->value, item->fit);
        result.allocation = allocated.allocation;
        result.status = allocated.allocation.status;
        result.page = allocated.page;
        break;
    }
    case COMMAND_FREE_ID:
        result.release = session_release_by_id(current, item->value);
        result.status = result.release.status;
        break;
    case COMMAND_FREE_ADDR:
        result.release = session_release_by_address(current, item->value);
        result.status = result.release.status;
        break;
    case COMMAND_SHOW:
        result.status = session_query_show(current, &result.view);
        if (result.status == MODEL_OK) {
            result.status = session_query_stats(current, &result.statistics);
        }
        break;
    case COMMAND_STATS:
        result.status = session_query_stats(current, &result.statistics);
        break;
    case COMMAND_DEFRAG: {
        session_compaction_result compacted = session_compact(current, item->option);
        result.compaction = compacted.compaction;
        result.status = compacted.compaction.status;
        result.page = compacted.page;
        break;
    }
    default:
        result.status = MODEL_INVALID_OPTION;
        break;
    }
    return result;
}
