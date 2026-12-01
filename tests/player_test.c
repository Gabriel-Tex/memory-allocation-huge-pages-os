#include "app/player.h"
#include "platform/page_inspection.h"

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

static void check_equivalent_players(const player *normal, const player *huge)
{
    const model_state *left = &normal->current.state;
    const model_state *right = &huge->current.state;
    assert(normal->step_index == huge->step_index);
    assert(left->total_size == right->total_size);
    assert(left->block_count == right->block_count);
    assert(left->next_id == right->next_id);
    assert(left->next_fit_cursor == right->next_fit_cursor);
    for (size_t i = 0; i < left->block_count; ++i) {
        assert(left->blocks[i].start == right->blocks[i].start);
        assert(left->blocks[i].size == right->blocks[i].size);
        assert(left->blocks[i].id == right->blocks[i].id);
        if (left->blocks[i].id == 0) continue;
        for (size_t offset = 0; offset < left->blocks[i].size; ++offset) {
            unsigned char first = 0, second = 0;
            int64_t id = (int64_t)left->blocks[i].id;
            session_status normal_read = session_read_active(&normal->current, id, offset,
                                                              &first, 1);
            session_status huge_read = session_read_active(&huge->current, id, offset,
                                                            &second, 1);
            assert(normal_read.model_status == MODEL_OK && normal_read.page.status == PAGE_OK);
            assert(huge_read.model_status == MODEL_OK && huge_read.page.status == PAGE_OK);
            assert(first == second && first == session_pattern_byte((uint64_t)id, offset));
        }
    }
}

static void test_huge_history_when_available(void)
{
    page_region probe = {0};
    page_result mapping = page_region_create(&probe, 1, PAGE_MODE_HUGE);
    if (mapping.status != PAGE_OK) {
        assert(mapping.status == PAGE_MAPPING_ERROR);
        puts("US-28: histórico HugeTLB pendente de pool reservado");
        return;
    }
    assert(page_region_inspect(&probe).status == PAGE_INSPECT_OK);
    assert(page_region_destroy(&probe).status == PAGE_OK);
    const char *script = "init 32\nalloc 8 next\nalloc 8 next\nalloc 8 next\n"
                         "freeid 1\nalloc 4 next\nalloc 6 next\ndefrag opt\n";
    player normal, huge;
    player_init(&normal, PAGE_MODE_NORMAL);
    player_init(&huge, PAGE_MODE_HUGE);
    FILE *file = script_file(script);
    assert(player_load_script(&normal, file).status == COMMAND_PARSE_OK);
    assert(fclose(file) == 0);
    file = script_file(script);
    assert(player_load_script(&huge, file).status == COMMAND_PARSE_OK);
    assert(fclose(file) == 0);
    for (size_t i = 0; i < 8; ++i) {
        assert(player_advance(&normal).status == PLAYER_OK);
        assert(player_advance(&huge).status == PLAYER_OK);
        assert(player_current_result(&normal)->status == MODEL_OK);
        assert(player_current_result(&huge)->status == MODEL_OK);
        check_equivalent_players(&normal, &huge);
    }
    assert(normal.current.state.next_fit_cursor == 0);
    assert(player_back(&normal).status == PLAYER_OK);
    assert(player_back(&huge).status == PLAYER_OK);
    check_equivalent_players(&normal, &huge);
    assert(player_advance(&normal).status == PLAYER_OK);
    assert(player_advance(&huge).status == PLAYER_OK);
    check_equivalent_players(&normal, &huge);
    assert(player_restart(&normal).status == PLAYER_OK);
    assert(player_restart(&huge).status == PLAYER_OK);
    check_equivalent_players(&normal, &huge);
    assert(player_dispose(&normal).model_status == MODEL_OK);
    assert(player_dispose(&huge).model_status == MODEL_OK);
    puts("US-28: histórico, compactação e dados equivalentes nos dois modos");
}

int main(void)
{
    test_next_fit_history();
    test_failure_defrag_and_replacement();
    test_huge_history_when_available();
    puts("US-19: histórico, volta, reinício e dados ativos válidos");
    return 0;
}
