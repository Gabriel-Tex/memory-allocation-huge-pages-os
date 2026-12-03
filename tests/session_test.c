#include "app/session.h"
#include "core/query.h"

#include <assert.h>
#include <stdio.h>

static allocation_result allocate_checked(session *current, int64_t size, session_fit fit,
                                          uint64_t id, size_t start)
{
    session_allocation_result answer = session_allocate(current, size, fit);
    assert(answer.page.status == PAGE_OK);
    assert(answer.allocation.status == MODEL_OK);
    assert(answer.allocation.affected_block.id == id);
    assert(answer.allocation.affected_block.start == start);
    return answer.allocation;
}

static void check_block_bytes(const session *current, uint64_t id, size_t size)
{
    unsigned char data[128];
    assert(size <= sizeof(data));
    session_status answer = session_read_active(current, (int64_t)id, 0, data, size);
    assert(answer.model_status == MODEL_OK && answer.page.status == PAGE_OK);
    for (size_t i = 0; i < size; ++i) {
        assert(data[i] == session_pattern_byte(id, i));
    }
}

static void test_normal_session(void)
{
    session current = {0};
    unsigned char value = 0;
    assert(session_read_active(&current, 1, 0, &value, 1).model_status == MODEL_NOT_INITIALIZED);
    assert(session_allocate(&current, 1, SESSION_FIRST).allocation.status == MODEL_NOT_INITIALIZED);
    assert(session_init_memory(&current, 64).model_status == MODEL_OK);
    assert(current.region.mode == PAGE_MODE_NORMAL && current.region.logical_size == 64);
    allocation_result allocation = allocate_checked(&current, 10, SESSION_FIRST, 1, 0);
    allocation_result_dispose(&allocation);
    check_block_bytes(&current, 1, 10);
    assert(page_region_read(&current.region, 10, &value, 1).status == PAGE_OK && value == 0);
    allocation = allocate_checked(&current, 8, SESSION_FIRST, 2, 10);
    allocation_result_dispose(&allocation);
    check_block_bytes(&current, 2, 8);
    assert(session_release_by_id(&current, 2).status == MODEL_OK);
    assert(session_read_active(&current, 2, 0, &value, 1).model_status == MODEL_ID_NOT_FOUND);
    check_block_bytes(&current, 1, 10);
    allocation = allocate_checked(&current, 6, SESSION_BEST, 3, 10);
    allocation_result_dispose(&allocation);
    check_block_bytes(&current, 3, 6);
    check_block_bytes(&current, 1, 10);
    assert(session_read_active(&current, 3, 6, &value, 1).page.status == PAGE_OUT_OF_RANGE);
    assert(session_read_active(&current, 0, 0, &value, 1).model_status == MODEL_INVALID_ID);
    assert(session_release_by_address(&current, 10).status == MODEL_OK);
    assert(session_read_active(&current, 3, 0, &value, 1).model_status == MODEL_ID_NOT_FOUND);

    allocation = allocate_checked(&current, 6, SESSION_WORST, 4, 10);
    allocation_result_dispose(&allocation);
    check_block_bytes(&current, 4, 6);
    query_statistics statistics = {0};
    assert(query_stats(&current.state, &statistics) == MODEL_OK);
    assert(statistics.occupied == 16 && statistics.free == 48);
    assert(current.state.next_id == 5 && current.state.next_fit_cursor == 16);
    assert(session_init_memory(&current, 0).model_status == MODEL_INVALID_SIZE);
    check_block_bytes(&current, 1, 10);
    assert(current.state.next_id == 5);
    assert(session_init_memory(&current, 32).model_status == MODEL_OK);
    assert(current.state.next_id == 1 && current.state.next_fit_cursor == 0);
    assert(current.state.block_count == 1 && current.region.logical_size == 32);
    assert(page_region_read(&current.region, 0, &value, 1).status == PAGE_OK && value == 0);
    assert(session_dispose(&current).model_status == MODEL_OK);
    assert(current.region.data == NULL && !model_is_initialized(&current.state));
}

static void make_official_fragment(session *current)
{
    assert(session_init_memory(current, 64).model_status == MODEL_OK);
    allocation_result allocation = allocate_checked(current, 10, SESSION_FIRST, 1, 0);
    allocation_result_dispose(&allocation);
    allocation = allocate_checked(current, 8, SESSION_FIRST, 2, 10);
    allocation_result_dispose(&allocation);
    allocation = allocate_checked(current, 6, SESSION_FIRST, 3, 18);
    allocation_result_dispose(&allocation);
    assert(session_release_by_id(current, 2).status == MODEL_OK);
}

static void test_compaction_data_official(void)
{
    const session_compact_option options[] = {
        SESSION_COMPACT_END, SESSION_COMPACT_INIT, SESSION_COMPACT_OPT,
    };
    const size_t first_positions[] = {0, 48, 0};
    const size_t third_positions[] = {10, 58, 10};
    const size_t costs[] = {6, 16, 6};
    const size_t movement_counts[] = {1, 2, 1};
    for (size_t i = 0; i < 3; ++i) {
        session current = {0};
        make_official_fragment(&current);
        session_compaction_result answer = session_compact(&current, (session_compact_option)99);
        assert(answer.compaction.status == MODEL_INVALID_OPTION);
        assert(current.state.next_fit_cursor == 24);
        check_block_bytes(&current, 1, 10);
        check_block_bytes(&current, 3, 6);

        answer = session_compact(&current, options[i]);
        assert(answer.compaction.status == MODEL_OK && answer.page.status == PAGE_OK);
        assert(answer.compaction.moved_count == movement_counts[i]);
        assert(answer.compaction.moved_bytes == costs[i]);
        assert(current.state.next_fit_cursor == 0 && current.state.next_id == 4);
        assert(current.state.blocks[i == 1 ? 1 : 0].id == 1);
        check_block_bytes(&current, 1, 10);
        check_block_bytes(&current, 3, 6);
        assert(model_validate(&current.state));
        query_view view = {0};
        assert(query_show(&current.state, &view) == MODEL_OK);
        size_t first = 0;
        size_t third = 0;
        for (size_t j = 0; j < view.block_count; ++j) {
            if (view.blocks[j].id == 1) first = view.blocks[j].start;
            if (view.blocks[j].id == 3) third = view.blocks[j].start;
        }
        assert(first == first_positions[i] && third == third_positions[i]);
        if (options[i] == SESSION_COMPACT_OPT) {
            assert(answer.compaction.cut == 2);
        }
        compaction_result_dispose(&answer.compaction);
        assert(session_release_by_address(&current, (int64_t)third).status == MODEL_OK);
        assert(session_dispose(&current).model_status == MODEL_OK);
    }
}

static void test_overlapping_compaction_data(void)
{
    const session_compact_option options[] = {SESSION_COMPACT_END, SESSION_COMPACT_INIT};
    for (size_t i = 0; i < 2; ++i) {
        session current = {0};
        assert(session_init_memory(&current, 32).model_status == MODEL_OK);
        allocation_result allocation = allocate_checked(&current, 10, SESSION_FIRST, 1, 0);
        allocation_result_dispose(&allocation);
        allocation = allocate_checked(&current, 3, SESSION_FIRST, 2, 10);
        allocation_result_dispose(&allocation);
        allocation = allocate_checked(&current, 10, SESSION_FIRST, 3, 13);
        allocation_result_dispose(&allocation);
        assert(session_release_by_id(&current, 2).status == MODEL_OK);
        session_compaction_result answer = session_compact(&current, options[i]);
        assert(answer.compaction.status == MODEL_OK && answer.page.status == PAGE_OK);
        assert(answer.compaction.moved_count == (i == 0 ? 1u : 2u));
        assert(answer.compaction.moved_bytes == (i == 0 ? 10u : 20u));
        check_block_bytes(&current, 1, 10);
        check_block_bytes(&current, 3, 10);
        assert(model_validate(&current.state));
        compaction_result_dispose(&answer.compaction);
        assert(session_dispose(&current).model_status == MODEL_OK);
    }
}

static void test_multiple_overlapping_moves(void)
{
    const session_compact_option options[] = {
        SESSION_COMPACT_END, SESSION_COMPACT_INIT, SESSION_COMPACT_OPT,
    };
    for (size_t choice = 0; choice < 3; ++choice) {
        session current = {0};
        assert(session_init_memory(&current, 64).model_status == MODEL_OK);
        const int64_t sizes[] = {10, 3, 10, 3, 10};
        const size_t starts[] = {0, 10, 13, 23, 26};
        for (size_t i = 0; i < 5; ++i) {
            allocation_result allocation = allocate_checked(&current, sizes[i], SESSION_FIRST,
                                                            i + 1, starts[i]);
            allocation_result_dispose(&allocation);
        }
        assert(session_release_by_id(&current, 2).status == MODEL_OK);
        assert(session_release_by_id(&current, 4).status == MODEL_OK);
        session_compaction_result answer = session_compact(&current, options[choice]);
        assert(answer.compaction.status == MODEL_OK && answer.page.status == PAGE_OK);
        check_block_bytes(&current, 1, 10);
        check_block_bytes(&current, 3, 10);
        check_block_bytes(&current, 5, 10);
        assert(model_validate(&current.state) && current.state.next_fit_cursor == 0);
        compaction_result_dispose(&answer.compaction);
        assert(session_dispose(&current).model_status == MODEL_OK);
    }
}

static void test_huge_session_when_available(void)
{
    session normal = {0};
    session huge = {.mode = PAGE_MODE_HUGE};
    assert(session_init_memory(&normal, 64).model_status == MODEL_OK);
    session_status initialized = session_init_memory(&huge, 64);
    if (initialized.page.status != PAGE_OK) {
        assert(initialized.model_status == MODEL_RESOURCE_ERROR);
        assert(huge.region.data == NULL && !model_is_initialized(&huge.state));
        puts("US-10: comparação física HugeTLB pendente de pool reservado");
    } else {
        assert(huge.region.mode == PAGE_MODE_HUGE && huge.region.page_size == 2u * 1024u * 1024u);
        session *both[] = {&normal, &huge};
        for (size_t i = 0; i < 2; ++i) {
            allocation_result allocation = allocate_checked(both[i], 10, SESSION_FIRST, 1, 0);
            allocation_result_dispose(&allocation);
            allocation = allocate_checked(both[i], 8, SESSION_FIRST, 2, 10);
            allocation_result_dispose(&allocation);
            assert(session_release_by_id(both[i], 1).status == MODEL_OK);
            allocation = allocate_checked(both[i], 6, SESSION_NEXT, 3, 18);
            allocation_result_dispose(&allocation);
            check_block_bytes(both[i], 2, 8);
            check_block_bytes(both[i], 3, 6);
            session_compaction_result compacted = session_compact(both[i], SESSION_COMPACT_INIT);
            assert(compacted.compaction.status == MODEL_OK);
            compaction_result_dispose(&compacted.compaction);
            check_block_bytes(both[i], 2, 8);
            check_block_bytes(both[i], 3, 6);
        }
        assert(normal.state.block_count == huge.state.block_count);
        for (size_t i = 0; i < normal.state.block_count; ++i) {
            assert(normal.state.blocks[i].start == huge.state.blocks[i].start);
            assert(normal.state.blocks[i].size == huge.state.blocks[i].size);
            assert(normal.state.blocks[i].id == huge.state.blocks[i].id);
        }
        query_statistics normal_stats = {0};
        query_statistics huge_stats = {0};
        assert(query_stats(&normal.state, &normal_stats) == MODEL_OK);
        assert(query_stats(&huge.state, &huge_stats) == MODEL_OK);
        assert(normal_stats.occupied == huge_stats.occupied);
        assert(normal_stats.free == huge_stats.free);
        assert(normal_stats.hole_count == huge_stats.hole_count);
    }
    assert(session_dispose(&huge).model_status == MODEL_OK);
    assert(session_dispose(&normal).model_status == MODEL_OK);
}

int main(void)
{
    test_normal_session();
    test_compaction_data_official();
    test_overlapping_compaction_data();
    test_multiple_overlapping_moves();
    test_huge_session_when_available();
    puts("US-10: dados ativos consistentes na sessão normal");
    return 0;
}
