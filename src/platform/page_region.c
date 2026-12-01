#define _GNU_SOURCE
#include "page_region.h"

#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define HUGE_PAGE_SIZE (2u * 1024u * 1024u)
#define HUGE_PAGE_LOG2 21

static page_result page_failure(page_status status, int system_errno)
{
    return (page_result){.status = status, .system_errno = system_errno};
}

static int page_in_bounds(const page_region *region, size_t offset, size_t size)
{
    return region != NULL && region->data != NULL &&
           offset <= region->logical_size && size <= region->logical_size - offset;
}

page_result page_region_create(page_region *region, size_t logical_size, page_mode mode)
{
    if (region == NULL || region->data != NULL || logical_size == 0 ||
        (mode != PAGE_MODE_NORMAL && mode != PAGE_MODE_HUGE)) {
        return page_failure(PAGE_INVALID_ARGUMENT, 0);
    }
    size_t page_size;
    int flags = MAP_PRIVATE | MAP_ANONYMOUS;
    if (mode == PAGE_MODE_NORMAL) {
        errno = 0;
        long system_page = sysconf(_SC_PAGESIZE);
        if (system_page <= 0) {
            return page_failure(PAGE_MAPPING_ERROR, errno != 0 ? errno : EINVAL);
        }
        page_size = (size_t)system_page;
    } else {
        page_size = HUGE_PAGE_SIZE;
        flags |= MAP_HUGETLB | (HUGE_PAGE_LOG2 << MAP_HUGE_SHIFT);
    }
    if (logical_size > SIZE_MAX - (page_size - 1)) {
        return page_failure(PAGE_OVERFLOW, 0);
    }
    size_t mapped_size = ((logical_size + page_size - 1) / page_size) * page_size;
    if (mapped_size > PTRDIFF_MAX) {
        return page_failure(PAGE_OVERFLOW, 0);
    }
    void *mapping = mmap(NULL, mapped_size, PROT_READ | PROT_WRITE, flags, -1, 0);
    if (mapping == MAP_FAILED) {
        return page_failure(PAGE_MAPPING_ERROR, errno);
    }
    if (mode == PAGE_MODE_NORMAL && madvise(mapping, mapped_size, MADV_NOHUGEPAGE) != 0) {
        int saved_errno = errno;
        if (munmap(mapping, mapped_size) != 0) {
            *region = (page_region){
                .data = mapping,
                .logical_size = logical_size,
                .mapped_size = mapped_size,
                .page_size = page_size,
                .mode = mode,
            };
            return page_failure(PAGE_UNMAP_ERROR, errno);
        }
        return page_failure(PAGE_ADVICE_ERROR, saved_errno);
    }
    /* Acesso à região inteira fora da medição para materializar páginas. */
    memset(mapping, 0, mapped_size);
    *region = (page_region){
        .data = mapping,
        .logical_size = logical_size,
        .mapped_size = mapped_size,
        .page_size = page_size,
        .mode = mode,
    };
    return page_failure(PAGE_OK, 0);
}

page_result page_region_destroy(page_region *region)
{
    if (region == NULL) {
        return page_failure(PAGE_INVALID_ARGUMENT, 0);
    }
    if (region->data == NULL) {
        return page_failure(PAGE_OK, 0);
    }
    if (munmap(region->data, region->mapped_size) != 0) {
        return page_failure(PAGE_UNMAP_ERROR, errno);
    }
    *region = (page_region){0};
    return page_failure(PAGE_OK, 0);
}

page_result page_region_read(const page_region *region, size_t offset, void *buffer, size_t size)
{
    if (!page_in_bounds(region, offset, size)) {
        return page_failure(PAGE_OUT_OF_RANGE, 0);
    }
    if (size != 0 && buffer == NULL) {
        return page_failure(PAGE_INVALID_ARGUMENT, 0);
    }
    if (size != 0) {
        memmove(buffer, region->data + offset, size);
    }
    return page_failure(PAGE_OK, 0);
}

page_result page_region_write(page_region *region, size_t offset, const void *buffer, size_t size)
{
    if (!page_in_bounds(region, offset, size)) {
        return page_failure(PAGE_OUT_OF_RANGE, 0);
    }
    if (size != 0 && buffer == NULL) {
        return page_failure(PAGE_INVALID_ARGUMENT, 0);
    }
    if (size != 0) {
        memmove(region->data + offset, buffer, size);
    }
    return page_failure(PAGE_OK, 0);
}

page_result page_region_check_range(const page_region *region, size_t offset, size_t size)
{
    return page_failure(page_in_bounds(region, offset, size) ? PAGE_OK : PAGE_OUT_OF_RANGE, 0);
}

page_result page_region_move(page_region *region, size_t destination, size_t origin, size_t size)
{
    if (!page_in_bounds(region, origin, size) || !page_in_bounds(region, destination, size)) {
        return page_failure(PAGE_OUT_OF_RANGE, 0);
    }
    if (size != 0) {
        memmove(region->data + destination, region->data + origin, size);
    }
    return page_failure(PAGE_OK, 0);
}
