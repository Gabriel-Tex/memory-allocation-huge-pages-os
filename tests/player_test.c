#include "app/player.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static FILE *script_file(const char *text)
{
    FILE *file = tmpfile();
    assert(file != NULL && fputs(text, file) >= 0);
    rewind(file);
    return file;
}

static void check_byte(const player *current, int64_t id, size_t offset)
{
    unsigned char value = 0;
    assert(session_read_active(&current->current, id, offset, &value, 1).model_status == MODEL_OK);
    assert(value == session_pattern_byte((uint64_t)id, offset));
}

static void test_next_fit_history(void)
{
    player current;
    player_init(&current, PAGE_MODE_NORMAL);
    FILE *file = script_file("# exemplo\ninit 32\nshow\nalloc 8 next\nalloc 8 next\n"
                             "alloc 8 next\nfreeid 1\nstats\nalloc 4 next\nalloc 6 next\n");
    assert(player_load_script(&current, file).status == COMMAND_PARSE_OK);
    fclose(file);
    assert(current.script.count == 7 && current.step_index == 0);
    assert(!model_is_initialized(&current.current.state));
    assert(player_back(&current).status == PLAYER_BOUNDARY);
    for (size_t i = 0; i < 7; ++i) {
        assert(player_advance(&current).status == PLAYER_OK);
    }
    assert(player_advance(&current).status == PLAYER_BOUNDARY);
    assert(current.current.state.next_fit_cursor == 6 && current.current.state.next_id == 6);
    check_byte(&current, 5, 5);
    const session_execution_result *last = player_current_result(&current);
    assert(last != NULL && last->allocation.affected_block.id == 5);
    assert(player_back(&current).status == PLAYER_OK);
    assert(current.current.state.next_fit_cursor == 28 && current.current.state.next_id == 5);
    assert(player_advance(&current).status == PLAYER_OK);
    assert(player_current_result(&current) == last);
    check_byte(&current, 5, 5);
    for (size_t i = 0; i < 7; ++i) {
        assert(player_back(&current).status == PLAYER_OK);
    }
    assert(current.step_index == 0 && !model_is_initialized(&current.current.state));
    assert(player_back(&current).status == PLAYER_BOUNDARY);
    assert(player_advance(&current).status == PLAYER_OK);
    assert(current.current.state.total_size == 32);
    assert(player_restart(&current).status == PLAYER_OK);
    assert(current.step_index == 0 && current.recorded_count == 0);
    assert(!model_is_initialized(&current.current.state));
    assert(player_dispose(&current).model_status == MODEL_OK);
}

static void test_failure_defrag_and_replacement(void)
{
    player current;
    player_init(&current, PAGE_MODE_NORMAL);
    FILE *file = script_file("init 24\nalloc 8 first\nalloc 8 first\nalloc 8 first\n"
                             "freeid 1\nfreeid 2\nalloc 17 next\ndefrag end\ninit 12\nalloc 4 next\n");
    assert(player_load_script(&current, file).status == COMMAND_PARSE_OK);
    fclose(file);
    for (size_t i = 0; i < 7; ++i) assert(player_advance(&current).status == PLAYER_OK);
    assert(player_current_result(&current)->status == MODEL_NO_SPACE);
    assert(current.current.state.next_id == 4 && current.current.state.next_fit_cursor == 24);
    assert(player_advance(&current).status == PLAYER_OK);
    assert(current.current.state.blocks[0].id == 3 && current.current.state.blocks[0].start == 0);
    check_byte(&current, 3, 7);
    assert(player_advance(&current).status == PLAYER_OK);
    assert(current.current.state.next_id == 1 && current.current.state.total_size == 12);
    assert(player_back(&current).status == PLAYER_OK);
    check_byte(&current, 3, 7);
    assert(player_back(&current).status == PLAYER_OK);
    assert(current.current.state.blocks[1].id == 3 && current.current.state.blocks[1].start == 16);
    check_byte(&current, 3, 7);
    assert(player_back(&current).status == PLAYER_OK);
    assert(current.current.state.blocks[1].id == 3 && current.current.state.next_id == 4);
    assert(player_advance(&current).status == PLAYER_OK);
    assert(player_current_result(&current)->status == MODEL_NO_SPACE);

    file = script_file("init 8\nalloc 1 bogus\n");
    assert(player_load_script(&current, file).status == COMMAND_PARSE_ALGORITHM);
    fclose(file);
    assert(current.step_index == 7 && current.script.count == 10);
    file = script_file("# vazio\nshow\nstats\n");
    assert(player_load_script(&current, file).status == COMMAND_PARSE_OK);
    fclose(file);
    assert(current.step_index == 0 && current.script.count == 0);
    assert(player_advance(&current).status == PLAYER_BOUNDARY);
    assert(player_dispose(&current).model_status == MODEL_OK);
}

int main(void)
{
    test_next_fit_history();
    test_failure_defrag_and_replacement();
    puts("US-19: histórico, volta, reinício e dados ativos válidos");
    return 0;
}
