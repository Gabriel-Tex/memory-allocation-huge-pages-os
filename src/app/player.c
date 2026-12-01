#include "player.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static player_navigation_result player_answer(player_status status,
                                              model_status model, page_result page)
{
    return (player_navigation_result){.status = status, .model = model, .page = page};
}

static player_navigation_result player_success(void)
{
    return player_answer(PLAYER_OK, MODEL_OK, (page_result){.status = PAGE_OK});
}

static void player_clear_records(player *current)
{
    for (size_t i = 0; i < current->recorded_count; ++i) {
        model_dispose(&current->records[i].before);
        model_dispose(&current->records[i].after);
        session_execution_result_dispose(&current->records[i].result);
    }
    free(current->records);
    current->records = NULL;
    current->recorded_count = 0;
}

void player_init(player *current, page_mode mode)
{
    if (current != NULL) {
        *current = (player){.current = {.mode = mode}};
    }
}

session_status player_dispose(player *current)
{
    if (current == NULL) {
        return (session_status){.model_status = MODEL_INVALID_STATE};
    }
    session_status disposed = session_dispose(&current->current);
    if (disposed.model_status != MODEL_OK || disposed.page.status != PAGE_OK) {
        return disposed;
    }
    player_clear_records(current);
    command_script_dispose(&current->script);
    current->step_index = 0;
    return disposed;
}

command_parse_result player_load_script(player *current, FILE *input)
{
    command_parse_result parsed = {.status = COMMAND_PARSE_RESOURCE};
    if (current == NULL || input == NULL) {
        return parsed;
    }
    command_script candidate = {0};
    parsed = command_load_script(input, &candidate);
    if (parsed.status != COMMAND_PARSE_OK) {
        return parsed;
    }
    size_t visual_count = 0;
    for (size_t i = 0; i < candidate.count; ++i) {
        if (candidate.items[i].kind == COMMAND_SHOW ||
            candidate.items[i].kind == COMMAND_STATS) {
            command_dispose(&candidate.items[i]);
        } else {
            candidate.items[visual_count++] = candidate.items[i];
        }
    }
    candidate.count = visual_count;
    session empty = {.mode = current->current.mode};
    session_status disposed = session_dispose(&current->current);
    if (disposed.model_status != MODEL_OK || disposed.page.status != PAGE_OK) {
        command_script_dispose(&candidate);
        parsed.status = COMMAND_PARSE_RESOURCE;
        return parsed;
    }
    player_clear_records(current);
    command_script_dispose(&current->script);
    current->current = empty;
    current->script = candidate;
    current->step_index = 0;
    return parsed;
}

player_navigation_result player_advance(player *current)
{
    if (current == NULL) {
        return player_answer(PLAYER_ERROR, MODEL_INVALID_STATE, (page_result){.status = PAGE_OK});
    }
    if (current->step_index >= current->script.count) {
        return player_answer(PLAYER_BOUNDARY, MODEL_OK, (page_result){.status = PAGE_OK});
    }
    if (current->step_index < current->recorded_count) {
        session_status restored = session_restore(&current->current,
                                                 &current->records[current->step_index].after);
        if (restored.model_status != MODEL_OK || restored.page.status != PAGE_OK) {
            return player_answer(PLAYER_ERROR, restored.model_status, restored.page);
        }
        ++current->step_index;
        return player_success();
    }
    model_state before = {0};
    model_status copied = model_copy(&before, &current->current.state);
    if (copied != MODEL_OK) {
        return player_answer(PLAYER_ERROR, copied, (page_result){.status = PAGE_OK});
    }
    if (current->recorded_count >= SIZE_MAX / sizeof(*current->records) ||
        current->current.state.block_count >= SIZE_MAX / sizeof(model_block)) {
        model_dispose(&before);
        return player_answer(PLAYER_ERROR, MODEL_RESOURCE_ERROR, (page_result){.status = PAGE_OK});
    }
    /* Cada comando pode acrescentar no máximo um bloco ao estado lógico. */
    size_t after_capacity = current->current.state.block_count + 1;
    model_block *after_blocks = malloc(after_capacity * sizeof(*after_blocks));
    if (after_blocks == NULL) {
        model_dispose(&before);
        return player_answer(PLAYER_ERROR, MODEL_RESOURCE_ERROR, (page_result){.status = PAGE_OK});
    }
    player_step_record *larger = realloc(current->records,
                                         (current->recorded_count + 1) * sizeof(*larger));
    if (larger == NULL) {
        free(after_blocks);
        model_dispose(&before);
        return player_answer(PLAYER_ERROR, MODEL_RESOURCE_ERROR, (page_result){.status = PAGE_OK});
    }
    current->records = larger;
    session_execution_result execution = session_execute(&current->current,
                                                         &current->script.items[current->step_index]);
    model_state after = current->current.state;
    if (model_is_initialized(&after)) {
        memcpy(after_blocks, after.blocks, after.block_count * sizeof(*after_blocks));
        after.blocks = after_blocks;
    } else {
        free(after_blocks);
        after.blocks = NULL;
    }
    current->records[current->recorded_count++] = (player_step_record){
        .before = before, .after = after, .result = execution,
    };
    ++current->step_index;
    return player_success();
}

player_navigation_result player_back(player *current)
{
    if (current == NULL) {
        return player_answer(PLAYER_ERROR, MODEL_INVALID_STATE, (page_result){.status = PAGE_OK});
    }
    if (current->step_index == 0) {
        return player_answer(PLAYER_BOUNDARY, MODEL_OK, (page_result){.status = PAGE_OK});
    }
    session_status restored = session_restore(&current->current,
                                             &current->records[current->step_index - 1].before);
    if (restored.model_status != MODEL_OK || restored.page.status != PAGE_OK) {
        return player_answer(PLAYER_ERROR, restored.model_status, restored.page);
    }
    --current->step_index;
    return player_success();
}

player_navigation_result player_restart(player *current)
{
    if (current == NULL) {
        return player_answer(PLAYER_ERROR, MODEL_INVALID_STATE, (page_result){.status = PAGE_OK});
    }
    model_state empty = {0};
    session_status restored = session_restore(&current->current, &empty);
    if (restored.model_status != MODEL_OK || restored.page.status != PAGE_OK) {
        return player_answer(PLAYER_ERROR, restored.model_status, restored.page);
    }
    player_clear_records(current);
    current->step_index = 0;
    return player_success();
}

const command *player_current_command(const player *current)
{
    return current != NULL && current->step_index != 0
               ? &current->script.items[current->step_index - 1] : NULL;
}

const session_execution_result *player_current_result(const player *current)
{
    return current != NULL && current->step_index != 0
               ? &current->records[current->step_index - 1].result : NULL;
}
