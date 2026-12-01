#ifndef PLAYER_H
#define PLAYER_H

#include "execution.h"

typedef struct {
    model_state before;
    model_state after;
    session_execution_result result;
} player_step_record;

typedef struct {
    session current;
    command_script script;
    player_step_record *records;
    size_t recorded_count;
    size_t step_index;
} player;

typedef enum {
    PLAYER_OK,
    PLAYER_BOUNDARY,
    PLAYER_ERROR
} player_status;

typedef struct {
    player_status status;
    model_status model;
    page_result page;
} player_navigation_result;

void player_init(player *current, page_mode mode);
session_status player_dispose(player *current);
command_parse_result player_load_script(player *current, FILE *input);
player_navigation_result player_advance(player *current);
player_navigation_result player_back(player *current);
player_navigation_result player_restart(player *current);
const command *player_current_command(const player *current);
const session_execution_result *player_current_result(const player *current);

#endif
