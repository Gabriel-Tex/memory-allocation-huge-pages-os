#include "app/player.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static int fail_malloc_once;
static int fail_realloc_once;

void *player_test_malloc(size_t size)
{
    if (fail_malloc_once) {
        fail_malloc_once = 0;
        return NULL;
    }
    return malloc(size);
}

void *player_test_realloc(void *pointer, size_t size)
{
    if (fail_realloc_once) {
        fail_realloc_once = 0;
        return NULL;
    }
    return realloc(pointer, size);
}

int main(void)
{
    player current;
    player_init(&current, PAGE_MODE_NORMAL);
    FILE *file = tmpfile();
    assert(file != NULL && fputs("init 8\nalloc 4 first\n", file) >= 0);
    rewind(file);
    assert(player_load_script(&current, file).status == COMMAND_PARSE_OK);
    fclose(file);

    fail_malloc_once = 1;
    assert(player_advance(&current).status == PLAYER_ERROR);
    assert(current.step_index == 0 && !model_is_initialized(&current.current.state));
    fail_realloc_once = 1;
    assert(player_advance(&current).status == PLAYER_ERROR);
    assert(current.step_index == 0 && !model_is_initialized(&current.current.state));
    assert(player_advance(&current).status == PLAYER_OK);
    assert(current.step_index == 1 && current.current.state.next_id == 1);
    fail_malloc_once = 1;
    assert(player_advance(&current).status == PLAYER_ERROR);
    assert(current.step_index == 1 && current.current.state.next_id == 1);
    assert(player_advance(&current).status == PLAYER_OK);
    assert(current.current.state.next_id == 2);
    assert(player_dispose(&current).model_status == MODEL_OK);
    puts("US-19/21: falhas de preparo não avançam o histórico");
    return 0;
}
