#include "platform/page_inspection.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static page_inspection inspect_fixture(page_mode mode, const char *fields)
{
    page_region region = {
        .data = (unsigned char *)(uintptr_t)0x1000,
        .mapped_size = 0x2000,
        .mode = mode,
    };
    FILE *file = tmpfile();
    assert(file != NULL);
    assert(fputs("1000-3000 rw-p 00000000 00:00 0\n", file) >= 0);
    assert(fputs(fields, file) >= 0);
    assert(fputs("4000-5000 rw-p 00000000 00:00 0\n", file) >= 0);
    rewind(file);
    page_inspection result = page_region_inspect_stream(&region, file);
    assert(fclose(file) == 0);
    return result;
}

int main(void)
{
    page_inspection result = inspect_fixture(PAGE_MODE_NORMAL,
        "KernelPageSize: 4 kB\nMMUPageSize: 4 kB\nVmFlags: rd wr mr mw me ac nh\n");
    assert(result.status == PAGE_INSPECT_OK && result.has_nh && !result.has_ht);
    result = inspect_fixture(PAGE_MODE_HUGE,
        "KernelPageSize: 2048 kB\nMMUPageSize: 2048 kB\nVmFlags: rd wr mr mw me ac ht\n");
    assert(result.status == PAGE_INSPECT_OK && result.has_ht);
    result = inspect_fixture(PAGE_MODE_HUGE,
        "KernelPageSize: 4 kB\nMMUPageSize: 4 kB\nVmFlags: rd wr nh\n");
    assert(result.status == PAGE_INSPECT_MISMATCH);
    result = inspect_fixture(PAGE_MODE_NORMAL,
        "KernelPageSize: 4 kB\nMMUPageSize: 4 kB\nVmFlags: rd wr\n");
    assert(result.status == PAGE_INSPECT_MISMATCH);
    result = inspect_fixture(PAGE_MODE_NORMAL, "KernelPageSize: 4 kB\n");
    assert(result.status == PAGE_INSPECT_INCOMPLETE);
    page_region missing = {.data = (unsigned char *)(uintptr_t)0x7000,
                           .mapped_size = 0x1000, .mode = PAGE_MODE_NORMAL};
    FILE *file = tmpfile();
    assert(file != NULL);
    assert(fputs("1000-3000 rw-p 00000000 00:00 0\n", file) >= 0);
    rewind(file);
    assert(page_region_inspect_stream(&missing, file).status == PAGE_INSPECT_NOT_FOUND);
    assert(fclose(file) == 0);
    assert(page_region_inspect_stream(NULL, NULL).status == PAGE_INSPECT_INVALID);

    page_region normal = {0};
    assert(page_region_create(&normal, 5001, PAGE_MODE_NORMAL).status == PAGE_OK);
    result = page_region_inspect(&normal);
    assert(result.status == PAGE_INSPECT_OK);
    assert(result.kernel_page_size == 4096 && result.mmu_page_size == 4096);
    assert(page_region_destroy(&normal).status == PAGE_OK);
    page_region huge = {0};
    page_result mapping = page_region_create(&huge, 1, PAGE_MODE_HUGE);
    if (mapping.status == PAGE_OK) {
        result = page_region_inspect(&huge);
        assert(result.status == PAGE_INSPECT_OK);
        assert(page_region_destroy(&huge).status == PAGE_OK);
    } else {
        assert(mapping.status == PAGE_MAPPING_ERROR);
        printf("US-22: HugeTLB indisponível (errno %d)\n", mapping.system_errno);
    }
    puts("US-22: inspeção normal e diagnósticos válidos");
    return 0;
}
