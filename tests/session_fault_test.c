#define _GNU_SOURCE
#include "app/session.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>

static int fail_mapping;
static int fail_advice;
static int fail_unmap_count;
static int fail_malloc_after = -1;
static int fail_write_after = -1;
static int fail_move_once;

void *model_test_malloc(size_t size)
{
    if (fail_malloc_after == 0) {
        return NULL;
    }
    if (fail_malloc_after > 0) {
        --fail_malloc_after;
    }
    return malloc(size);
}

void *page_test_mmap(void *address, size_t length, int protection, int flags,
                     int descriptor, off_t offset)
{
    if (fail_mapping) {
        errno = ENOMEM;
        return MAP_FAILED;
    }
    return mmap(address, length, protection, flags, descriptor, offset);
}

int page_test_madvise(void *address, size_t length, int advice)
{
    if (fail_advice) {
        errno = EINVAL;
        return -1;
    }
    return madvise(address, length, advice);
}

int page_test_munmap(void *address, size_t length)
{
    if (fail_unmap_count > 0) {
        --fail_unmap_count;
        errno = EIO;
        return -1;
    }
    return munmap(address, length);
}

page_result session_test_write(page_region *region, size_t offset,
                               const void *buffer, size_t size)
{
    if (fail_write_after == 0) {
        return (page_result){.status = PAGE_OUT_OF_RANGE};
    }
    if (fail_write_after > 0) {
        --fail_write_after;
    }
    return page_region_write(region, offset, buffer, size);
}

page_result session_test_move(page_region *region, size_t destination,
                              size_t origin, size_t size)
{
    if (fail_move_once) {
        fail_move_once = 0;
        return (page_result){.status = PAGE_OUT_OF_RANGE};
    }
    return page_region_move(region, destination, origin, size);
}

static void check_first_byte(const session *current, uint64_t id)
{
    unsigned char byte = 0;
    session_status answer = session_read_active(current, (int64_t)id, 0, &byte, 1);
    assert(answer.model_status == MODEL_OK && answer.page.status == PAGE_OK);
    assert(byte == session_pattern_byte(id, 0));
}

int main(void)
{
    session current = {0};
    assert(session_init_memory(&current, 64).model_status == MODEL_OK);
    session_allocation_result allocation = session_allocate(&current, 10, SESSION_FIRST);
    assert(allocation.allocation.status == MODEL_OK);
    allocation_result_dispose(&allocation.allocation);
    check_first_byte(&current, 1);

    fail_mapping = 1;
    session_status initialized = session_init_memory(&current, 128);
    assert(initialized.model_status == MODEL_RESOURCE_ERROR);
    assert(initialized.page.status == PAGE_MAPPING_ERROR);
    fail_mapping = 0;
    fail_advice = 1;
    initialized = session_init_memory(&current, 128);
    assert(initialized.page.status == PAGE_ADVICE_ERROR);
    fail_advice = 0;
    fail_unmap_count = 1;
    initialized = session_init_memory(&current, 128);
    assert(initialized.page.status == PAGE_UNMAP_ERROR);
    assert(current.region.logical_size == 64 && current.state.total_size == 64);
    assert(current.state.next_id == 2 && current.state.next_fit_cursor == 10);
    check_first_byte(&current, 1);
    fail_unmap_count = 2;
    initialized = session_init_memory(&current, 128);
    assert(initialized.page.status == PAGE_UNMAP_ERROR);
    assert(current.pending_region.data != NULL && current.region.logical_size == 64);
    check_first_byte(&current, 1);
    assert(session_init_memory(&current, 128).model_status == MODEL_OK);
    assert(current.pending_region.data == NULL && current.region.logical_size == 128);

    assert(session_init_memory(&current, 64).model_status == MODEL_OK);
    allocation = session_allocate(&current, 10, SESSION_FIRST);
    assert(allocation.allocation.status == MODEL_OK);
    allocation_result_dispose(&allocation.allocation);

    fail_malloc_after = 0;
    allocation = session_allocate(&current, 4, SESSION_FIRST);
    assert(allocation.allocation.status == MODEL_RESOURCE_ERROR);
    allocation_result_dispose(&allocation.allocation);
    fail_malloc_after = -1;
    fail_write_after = 0;
    allocation = session_allocate(&current, 4, SESSION_FIRST);
    assert(allocation.allocation.status == MODEL_RESOURCE_ERROR);
    assert(allocation.page.status == PAGE_OUT_OF_RANGE);
    allocation_result_dispose(&allocation.allocation);
    fail_write_after = -1;
    assert(current.state.next_id == 2 && current.state.next_fit_cursor == 10);
    check_first_byte(&current, 1);
    assert(model_validate(&current.state));

    assert(session_init_memory(&current, 8192).model_status == MODEL_OK);
    allocation = session_allocate(&current, 1, SESSION_FIRST);
    assert(allocation.allocation.status == MODEL_OK);
    allocation_result_dispose(&allocation.allocation);
    fail_write_after = 1;
    allocation = session_allocate(&current, 5000, SESSION_FIRST);
    assert(allocation.allocation.status == MODEL_RESOURCE_ERROR);
    assert(allocation.page.status == PAGE_OUT_OF_RANGE);
    allocation_result_dispose(&allocation.allocation);
    assert(current.state.next_id == 2 && current.state.next_fit_cursor == 1);
    check_first_byte(&current, 1);
    fail_write_after = -1;
    allocation = session_allocate(&current, 5000, SESSION_FIRST);
    assert(allocation.allocation.status == MODEL_OK && allocation.allocation.affected_block.id == 2);
    allocation_result_dispose(&allocation.allocation);
    unsigned char bytes[256];
    for (size_t offset = 0; offset < 5000; offset += sizeof(bytes)) {
        size_t count = 5000 - offset;
        if (count > sizeof(bytes)) {
            count = sizeof(bytes);
        }
        assert(session_read_active(&current, 2, offset, bytes, count).page.status == PAGE_OK);
        for (size_t i = 0; i < count; ++i) {
            assert(bytes[i] == session_pattern_byte(2, offset + i));
        }
    }

    assert(session_release_by_id(&current, 1).status == MODEL_OK);
    assert(current.state.blocks[1].id == 2 && current.state.blocks[1].start == 1);
    fail_malloc_after = 0;
    session_compaction_result compacted = session_compact(&current, SESSION_COMPACT_END);
    assert(compacted.compaction.status == MODEL_RESOURCE_ERROR);
    compaction_result_dispose(&compacted.compaction);
    fail_malloc_after = -1;
    fail_move_once = 1;
    compacted = session_compact(&current, SESSION_COMPACT_END);
    assert(compacted.compaction.status == MODEL_RESOURCE_ERROR);
    assert(compacted.page.status == PAGE_OUT_OF_RANGE);
    compaction_result_dispose(&compacted.compaction);
    assert(current.state.blocks[1].start == 1 && current.state.next_fit_cursor == 5001);
    assert(session_read_active(&current, 2, 4999, bytes, 1).page.status == PAGE_OK);
    assert(bytes[0] == session_pattern_byte(2, 4999));
    compacted = session_compact(&current, SESSION_COMPACT_END);
    assert(compacted.compaction.status == MODEL_OK);
    assert(compacted.compaction.moved_count == 1 && compacted.compaction.moved_bytes == 5000);
    assert(current.state.blocks[0].id == 2 && current.state.blocks[0].start == 0);
    compaction_result_dispose(&compacted.compaction);
    assert(session_read_active(&current, 2, 4999, bytes, 1).page.status == PAGE_OK);
    assert(bytes[0] == session_pattern_byte(2, 4999));

    fail_unmap_count = 1;
    assert(session_dispose(&current).page.status == PAGE_UNMAP_ERROR);
    assert(current.state.next_id == 3 && current.region.data != NULL);
    assert(session_dispose(&current).model_status == MODEL_OK);
    puts("US-10/14: falhas preservam estado e dados ativos");
    return 0;
}
