#include "platform/page_region.h"
#include "presentation/text.h"

#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void test_normal_mapping(void)
{
    page_region region = {0};
    long system_page = sysconf(_SC_PAGESIZE);
    assert(system_page > 0);
    assert(page_region_create(&region, 5001, PAGE_MODE_NORMAL).status == PAGE_OK);
    assert(region.data != NULL && region.logical_size == 5001);
    assert(region.page_size == (size_t)system_page);
    assert(region.mapped_size == ((5001 + region.page_size - 1) / region.page_size) * region.page_size);
    assert(region.mode == PAGE_MODE_NORMAL);
    unsigned char value = 255;
    assert(page_region_read(&region, 5000, &value, 1).status == PAGE_OK && value == 0);
    value = 0x5a;
    assert(page_region_write(&region, 5000, &value, 1).status == PAGE_OK);
    value = 0;
    assert(page_region_read(&region, 5000, &value, 1).status == PAGE_OK && value == 0x5a);
    assert(page_region_read(&region, 5001, &value, 1).status == PAGE_OUT_OF_RANGE);
    assert(page_region_write(&region, 5001, &value, 1).status == PAGE_OUT_OF_RANGE);
    assert(page_region_write(&region, SIZE_MAX, &value, 1).status == PAGE_OUT_OF_RANGE);
    assert(page_region_read(&region, 5001, NULL, 0).status == PAGE_OK);
    assert(page_region_write(&region, 0, NULL, 1).status == PAGE_INVALID_ARGUMENT);
    assert(page_region_create(&region, 1, PAGE_MODE_NORMAL).status == PAGE_INVALID_ARGUMENT);
    assert(region.logical_size == 5001 && region.data != NULL);
    assert(page_region_destroy(&region).status == PAGE_OK);
    assert(region.data == NULL && region.logical_size == 0);
    assert(page_region_destroy(&region).status == PAGE_OK);
}

static void test_invalid_sizes(void)
{
    page_region region = {0};
    assert(page_region_create(&region, 0, PAGE_MODE_NORMAL).status == PAGE_INVALID_ARGUMENT);
    assert(page_region_create(&region, SIZE_MAX, PAGE_MODE_NORMAL).status == PAGE_OVERFLOW);
    assert(region.data == NULL);
    assert(page_region_read(&region, 0, NULL, 0).status == PAGE_OUT_OF_RANGE);
    assert(page_region_write(&region, 0, NULL, 0).status == PAGE_OUT_OF_RANGE);
}

static void test_overlapping_move(void)
{
    page_region region = {0};
    assert(page_region_create(&region, 32, PAGE_MODE_NORMAL).status == PAGE_OK);
    unsigned char original[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    unsigned char observed[8] = {0};
    assert(page_region_write(&region, 0, original, sizeof(original)).status == PAGE_OK);
    assert(page_region_check_range(&region, 4, 8).status == PAGE_OK);
    assert(page_region_move(&region, 4, 0, 8).status == PAGE_OK);
    assert(page_region_read(&region, 4, observed, sizeof(observed)).status == PAGE_OK);
    assert(memcmp(original, observed, sizeof(original)) == 0);
    assert(page_region_move(&region, 0, 4, 8).status == PAGE_OK);
    assert(page_region_read(&region, 0, observed, sizeof(observed)).status == PAGE_OK);
    assert(memcmp(original, observed, sizeof(original)) == 0);
    assert(page_region_move(&region, 30, 0, 8).status == PAGE_OUT_OF_RANGE);
    assert(page_region_check_range(&region, 30, 8).status == PAGE_OUT_OF_RANGE);
    assert(page_region_destroy(&region).status == PAGE_OK);
}

static void test_hugetlb_mapping(void)
{
    page_region region = {0};
    page_result result = page_region_create(&region, 1, PAGE_MODE_HUGE);
    if (result.status == PAGE_OK) {
        assert(region.mode == PAGE_MODE_HUGE && region.logical_size == 1);
        assert(region.page_size == 2u * 1024u * 1024u);
        assert(region.mapped_size == region.page_size);
        unsigned char value = 1;
        assert(page_region_read(&region, 0, &value, 1).status == PAGE_OK && value == 0);
        assert(page_region_read(&region, 1, &value, 1).status == PAGE_OUT_OF_RANGE);
        assert(page_region_destroy(&region).status == PAGE_OK);
    } else {
        assert(result.status == PAGE_MAPPING_ERROR);
        assert(result.system_errno != 0 && region.data == NULL);
        char message[160];
        assert(text_page_message(result, PAGE_MODE_HUGE, message, sizeof(message)) > 0);
        assert(strstr(message, "HugeTLB") != NULL);
        printf("US-09: %s\n", message);
    }
}

int main(void)
{
    test_normal_mapping();
    test_invalid_sizes();
    test_overlapping_move();
    test_hugetlb_mapping();
    puts("US-08: região normal válida");
    return 0;
}
