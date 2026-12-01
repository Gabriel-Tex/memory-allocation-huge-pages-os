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
            allocation = allocate_checked(both[i], 6, SESSION_NEXT, 3, 0);
            allocation_result_dispose(&allocation);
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
    test_huge_session_when_available();
    puts("US-10: dados ativos consistentes na sessão normal");
    return 0;
}
