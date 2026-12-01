#ifndef PAGE_REGION_H
#define PAGE_REGION_H

#include <stddef.h>

typedef enum {
    PAGE_MODE_NORMAL,
    PAGE_MODE_HUGE
} page_mode;

typedef enum {
    PAGE_OK,
    PAGE_INVALID_ARGUMENT,
    PAGE_OVERFLOW,
    PAGE_MAPPING_ERROR,
    PAGE_ADVICE_ERROR,
    PAGE_UNMAP_ERROR,
    PAGE_OUT_OF_RANGE
} page_status;

typedef struct {
    page_status status;
    int system_errno;
} page_result;

typedef struct {
    unsigned char *data;
    size_t logical_size;
    size_t mapped_size;
    size_t page_size;
    page_mode mode;
} page_region;

/* A região de destino deve começar vazia; em falha de limpeza, destroy permite tentar novamente. */
page_result page_region_create(page_region *region, size_t logical_size, page_mode mode);
page_result page_region_destroy(page_region *region);
page_result page_region_read(const page_region *region, size_t offset, void *buffer, size_t size);
page_result page_region_write(page_region *region, size_t offset, const void *buffer, size_t size);
page_result page_region_check_range(const page_region *region, size_t offset, size_t size);
page_result page_region_move(page_region *region, size_t destination, size_t origin, size_t size);

#endif
