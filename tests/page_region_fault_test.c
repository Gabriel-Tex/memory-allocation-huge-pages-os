#define _GNU_SOURCE
#include "platform/page_region.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <sys/mman.h>

static int fail_mapping;
static int fail_advice;
static int fail_unmap;
static int last_flags;
static size_t last_length;

void *page_test_mmap(void *address, size_t length, int protection, int flags,
                     int descriptor, off_t offset)
{
    last_flags = flags;
    last_length = length;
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
    if (fail_unmap) {
        errno = EIO;
        return -1;
    }
    return munmap(address, length);
}

int main(void)
{
    page_region region = {0};
    fail_mapping = 1;
    page_result result = page_region_create(&region, 64, PAGE_MODE_NORMAL);
    assert(result.status == PAGE_MAPPING_ERROR && result.system_errno == ENOMEM);
    assert(region.data == NULL);
    result = page_region_create(&region, 1, PAGE_MODE_HUGE);
    assert(result.status == PAGE_MAPPING_ERROR && result.system_errno == ENOMEM);
    assert(region.data == NULL && last_length == 2u * 1024u * 1024u);
    assert((last_flags & MAP_HUGETLB) != 0);
    assert((last_flags >> MAP_HUGE_SHIFT) == 21);
    fail_mapping = 0;
    fail_advice = 1;
    result = page_region_create(&region, 64, PAGE_MODE_NORMAL);
    assert(result.status == PAGE_ADVICE_ERROR && result.system_errno == EINVAL);
    assert(region.data == NULL);
    fail_unmap = 1;
    result = page_region_create(&region, 64, PAGE_MODE_NORMAL);
    assert(result.status == PAGE_UNMAP_ERROR && result.system_errno == EIO);
    assert(region.data != NULL);
    fail_unmap = 0;
    assert(page_region_destroy(&region).status == PAGE_OK);
    fail_advice = 0;
    assert(page_region_create(&region, 64, PAGE_MODE_NORMAL).status == PAGE_OK);
    fail_unmap = 1;
    result = page_region_destroy(&region);
    assert(result.status == PAGE_UNMAP_ERROR && result.system_errno == EIO);
    assert(region.data != NULL);
    fail_unmap = 0;
    assert(page_region_destroy(&region).status == PAGE_OK);
    puts("US-08: falhas de mapeamento, preparo e liberação tratadas");
    return 0;
}
