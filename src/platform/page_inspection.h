#ifndef PAGE_INSPECTION_H
#define PAGE_INSPECTION_H

#include "page_region.h"

#include <stdio.h>

typedef enum {
    PAGE_INSPECT_OK,
    PAGE_INSPECT_INVALID,
    PAGE_INSPECT_IO,
    PAGE_INSPECT_NOT_FOUND,
    PAGE_INSPECT_INCOMPLETE,
    PAGE_INSPECT_MISMATCH
} page_inspect_status;

typedef struct {
    page_inspect_status status;
    int system_errno;
    size_t kernel_page_size;
    size_t mmu_page_size;
    int has_ht;
    int has_nh;
} page_inspection;

/* Confere o VMA que contém toda a região; nunca infere o tipo a partir do pedido ao mmap. */
page_inspection page_region_inspect(const page_region *region);
page_inspection page_region_inspect_stream(const page_region *region, FILE *stream);
const char *page_inspect_reason(page_inspect_status status);

#endif
