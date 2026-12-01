#include "app/execution.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static session_execution_result execute_line(session *current, const char *line, size_t number)
{
    command parsed = {0};
    assert(command_parse_line(line, number, &parsed).status == COMMAND_PARSE_OK);
    session_execution_result result = session_execute(current, &parsed);
    command_dispose(&parsed);
    return result;
}

static void test_dispatch_and_queries(void)
{
    session current = {0};
    session_execution_result result = execute_line(&current, "show", 2);
    assert(result.status == MODEL_NOT_INITIALIZED && result.line_number == 2);
    assert(current.region.data == NULL);
    result = execute_line(&current, "stats", 3);
    assert(result.status == MODEL_NOT_INITIALIZED && result.line_number == 3);
    result = execute_line(&current, "alloc 1 first", 4);
    assert(result.status == MODEL_NOT_INITIALIZED && result.line_number == 4);
    session_execution_result_dispose(&result);

    result = execute_line(&current, "init 64", 5);
    assert(result.status == MODEL_OK && current.region.data != NULL);
    result = execute_line(&current, "alloc 10 first", 6);
    assert(result.status == MODEL_OK && result.allocation.affected_block.id == 1);
    session_execution_result_dispose(&result);
    result = execute_line(&current, "alloc 8 first", 7);
    assert(result.status == MODEL_OK && result.allocation.affected_block.id == 2);
    session_execution_result_dispose(&result);
    result = execute_line(&current, "alloc 6 first", 8);
    assert(result.status == MODEL_OK && result.allocation.affected_block.id == 3);
    session_execution_result_dispose(&result);
    result = execute_line(&current, "freeid 2", 9);
    assert(result.status == MODEL_OK && result.release.affected_block.id == 2);
    result = execute_line(&current, "freeid 99", 10);
    assert(result.status == MODEL_ID_NOT_FOUND && result.line_number == 10);
    assert(current.state.next_id == 4 && current.state.next_fit_cursor == 24);

    result = execute_line(&current, "defrag opt", 11);
    assert(result.status == MODEL_OK && result.compaction.cut == 2);
    assert(result.compaction.moved_count == 1 && result.compaction.moved_bytes == 6);
    session_execution_result_dispose(&result);
    result = execute_line(&current, "show", 12);
    assert(result.status == MODEL_OK && result.view.block_count == 3);
    assert(result.view.blocks[0].id == 1 && result.view.blocks[0].start == 0);
    assert(result.view.blocks[1].id == 3 && result.view.blocks[1].start == 10);
    assert(result.statistics.occupied == 16 && result.statistics.free == 48);
    assert(result.statistics.hole_count == 1 && result.statistics.usage_percent == 25.0);
    result = execute_line(&current, "stats", 13);
    assert(result.status == MODEL_OK && result.statistics.largest_hole == 48);
    assert(current.state.next_fit_cursor == 0 && current.state.next_id == 4);
    unsigned char byte = 0;
    assert(session_read_active(&current, 3, 5, &byte, 1).model_status == MODEL_OK);
    assert(byte == session_pattern_byte(3, 5));
    result = execute_line(&current, "freeaddr 10", 14);
    assert(result.status == MODEL_OK && result.release.affected_block.id == 3);
    result = execute_line(&current, "init 32", 15);
    assert(result.status == MODEL_OK && current.state.next_id == 1);
    assert(current.state.next_fit_cursor == 0 && current.state.total_size == 32);
    assert(session_dispose(&current).model_status == MODEL_OK);
}

static void test_direct_equivalence_and_errors(void)
{
    session parsed = {0};
    session direct = {0};
    const char *lines[] = {
        "init 32", "alloc 8 next", "alloc 8 next", "alloc 8 next",
        "freeid 1", "alloc 4 next", "alloc 6 next", "alloc 9 first",
        "freeaddr 16", "defrag end", "show", "stats",
    };
    for (size_t i = 0; i < sizeof(lines) / sizeof(lines[0]); ++i) {
        session_execution_result result = execute_line(&parsed, lines[i], i + 1);
        if (i == 7) {
            assert(result.status == MODEL_NO_SPACE && result.line_number == 8);
            assert(result.allocation.requested_size == 9);
            assert(result.allocation.free_total == 6 && result.allocation.largest_hole == 4);
        } else {
            assert(result.status == MODEL_OK);
        }
        session_execution_result_dispose(&result);
        switch (i) {
        case 0: assert(session_init_memory(&direct, 32).model_status == MODEL_OK); break;
        case 1: case 2: case 3: {
            session_allocation_result allocated = session_allocate(&direct, 8, SESSION_NEXT);
            assert(allocated.allocation.status == MODEL_OK);
            allocation_result_dispose(&allocated.allocation);
            break;
        }
        case 4: assert(session_release_by_id(&direct, 1).status == MODEL_OK); break;
        case 5: case 6: {
            session_allocation_result allocated = session_allocate(&direct, i == 5 ? 4 : 6,
                                                                   SESSION_NEXT);
            assert(allocated.allocation.status == MODEL_OK);
            allocation_result_dispose(&allocated.allocation);
            break;
        }
        case 7: {
            session_allocation_result allocated = session_allocate(&direct, 9, SESSION_FIRST);
            assert(allocated.allocation.status == MODEL_NO_SPACE);
            allocation_result_dispose(&allocated.allocation);
            break;
        }
        case 8: assert(session_release_by_address(&direct, 16).status == MODEL_OK); break;
        case 9: {
            session_compaction_result compacted = session_compact(&direct, SESSION_COMPACT_END);
            assert(compacted.compaction.status == MODEL_OK);
            compaction_result_dispose(&compacted.compaction);
            break;
        }
        default: break;
        }
        assert(model_validate(&parsed.state));
        assert(parsed.state.total_size == direct.state.total_size);
        assert(parsed.state.block_count == direct.state.block_count);
        assert(parsed.state.next_id == direct.state.next_id);
        assert(parsed.state.next_fit_cursor == direct.state.next_fit_cursor);
        for (size_t j = 0; j < parsed.state.block_count; ++j) {
            assert(parsed.state.blocks[j].id == direct.state.blocks[j].id);
            assert(parsed.state.blocks[j].start == direct.state.blocks[j].start);
            assert(parsed.state.blocks[j].size == direct.state.blocks[j].size);
        }
    }
    assert(session_dispose(&parsed).model_status == MODEL_OK);
    assert(session_dispose(&direct).model_status == MODEL_OK);
}

static void test_all_variants(void)
{
    const char *fits[] = {"first", "best", "worst", "next"};
    const char *options[] = {"end", "init", "opt"};
    for (size_t i = 0; i < 4; ++i) {
        session current = {0};
        session_execution_result result = execute_line(&current, "init 32", 1);
        assert(result.status == MODEL_OK);
        char line[32];
        snprintf(line, sizeof(line), "alloc 8 %s", fits[i]);
        result = execute_line(&current, line, 2);
        assert(result.status == MODEL_OK && result.allocation.affected_block.id == 1);
        session_execution_result_dispose(&result);
        assert(session_dispose(&current).model_status == MODEL_OK);
    }
    for (size_t i = 0; i < 3; ++i) {
        session current = {0};
        session_execution_result result = execute_line(&current, "init 32", 1);
        assert(result.status == MODEL_OK);
        result = execute_line(&current, "alloc 8 first", 2);
        assert(result.status == MODEL_OK);
        session_execution_result_dispose(&result);
        char line[32];
        snprintf(line, sizeof(line), "defrag %s", options[i]);
        result = execute_line(&current, line, 3);
        assert(result.status == MODEL_OK && result.compaction.cut ==
               (i == 1 ? 0u : 1u));
        session_execution_result_dispose(&result);
        assert(session_dispose(&current).model_status == MODEL_OK);
    }
    session current = {0};
    session_execution_result result = execute_line(&current, "defrag end", 4);
    assert(result.status == MODEL_NOT_INITIALIZED && result.line_number == 4);
    result = execute_line(&current, "init -1", 5);
    assert(result.status == MODEL_INVALID_SIZE && current.region.data == NULL);
    assert(session_dispose(&current).model_status == MODEL_OK);
}

int main(void)
{
    test_dispatch_and_queries();
    test_direct_equivalence_and_errors();
    test_all_variants();
    puts("US-16: despacho comum e consultas consistentes");
    return 0;
}
